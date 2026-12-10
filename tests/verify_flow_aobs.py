"""Offline verification of every Nax-Flow AOB signature, static CRT, and clean DLL load/unload safety."""

import ctypes
import os
import re
import shutil
import struct
import sys
import tempfile


def load_pe_sections(exe_path: str):
    with open(exe_path, "rb") as f:
        data = f.read()
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    num_sec = struct.unpack_from("<H", data, pe_off + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe_off + 20)[0]
    base_of_code = struct.unpack_from("<I", data, pe_off + 24 + 20)[0]
    sec_off = pe_off + 24 + opt_size
    secs = []
    exact_code = None
    best_code = None
    best_rdata = None

    for i in range(num_sec):
        o = sec_off + i * 40
        name = data[o : o + 8].rstrip(b"\x00").decode("ascii", "ignore")
        vsize, vaddr, rsize, rptr, _, _, _, _, chars = struct.unpack_from("<IIIIIIHHI", data, o + 8)
        secs.append((name, vaddr, vsize, rptr, rsize, chars))
        if base_of_code and vaddr == base_of_code and (chars & 0xE0000000) == 0x60000000:
            exact_code = (vaddr, data[rptr : rptr + rsize])
        elif (chars & 0xE0000020) == 0x60000020:
            if best_code is None or rsize > best_code[1]:
                best_code = (vaddr, rsize, rptr)
        if (chars & 0xE0000000) == 0x40000000:
            span = min(vsize, rsize) if rsize > 0 else vsize
            if best_rdata is None or span > len(best_rdata[1]):
                best_rdata = (vaddr, data[rptr : rptr + span])

    code_span = exact_code if exact_code is not None else (best_code[0], data[best_code[2] : best_code[2] + best_code[1]])
    if code_span is None or best_rdata is None:
        raise RuntimeError("Failed to locate primary code or read-only data section.")
    return code_span[0], code_span[1], best_rdata[0], best_rdata[1], secs


def find_unique(code: bytes, cva: int, pat: str) -> int:
    parts = [re.escape(bytes([int(x, 16)])) if x != "??" else b"." for x in pat.split()]
    hits = [m.start() for m in re.finditer(b"".join(parts), code, re.DOTALL)]
    if len(hits) != 1:
        raise AssertionError(f"Expected 1 hit for '{pat}', got {len(hits)}")
    return hits[0]


def rip_rel(code: bytes, cva: int, off: int, disp_off: int, ins_len: int) -> int:
    disp = struct.unpack_from("<i", code, off + disp_off)[0]
    return cva + off + ins_len + disp


def load_pe_imports_with_funcs(dll_path: str):
    with open(dll_path, "rb") as f:
        data = f.read()
    assert data[:2] == b"MZ"
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    assert data[pe : pe + 4] == b"PE\x00\x00"
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    opts = struct.unpack_from("<H", data, pe + 20)[0]
    seco = pe + 24 + opts
    secs = []
    for i in range(nsec):
        o = seco + i * 40
        vs, va, rs, rp = struct.unpack_from("<IIII", data, o + 8)
        secs.append((va, vs, rp, rs))

    def r2o(rva):
        for va, vs, rp, rs in secs:
            if va <= rva < va + max(vs, rs) and (rva - va) < rs:
                return rp + (rva - va)
        return None

    imp_rva, imp_size = struct.unpack_from("<II", data, pe + 24 + 120)
    if imp_rva == 0 or imp_size == 0:
        return {}, []
    io = r2o(imp_rva)
    dlls = []
    funcs_by_dll = {}
    while True:
        orig_first, _, _, name_rva, first_thunk = struct.unpack_from("<IIIII", data, io)
        if orig_first == 0 and name_rva == 0 and first_thunk == 0:
            break
        no = r2o(name_rva)
        dll = data[no : data.index(b"\x00", no)].decode("ascii").lower()
        dlls.append(dll)
        to = r2o(orig_first if orig_first else first_thunk)
        fn_list = []
        while to is not None:
            val = struct.unpack_from("<Q", data, to)[0]
            if val == 0:
                break
            if not (val & (1 << 63)):
                fo = r2o(val + 2)
                if fo is not None:
                    fn_list.append(data[fo : data.index(b"\x00", fo)].decode("ascii"))
            to += 8
        funcs_by_dll[dll] = fn_list
        io += 20
    return funcs_by_dll, dlls


def run_all(exe_path: str) -> int:
    cva, code, rva_rd, rdata, secs = load_pe_sections(exe_path)
    repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    dist_dir = os.path.join(repo_root, "dist")
    passed = 0
    failed = 0

    def assert_writable(rva: int, label: str):
        for name, va, vs, _, rs, chars in secs:
            if va <= rva < va + max(vs, rs):
                assert (chars & 0x80000000) != 0, f"{label} at 0x{rva:X} is in non-writable section {name}"
                return
        raise AssertionError(f"{label} at 0x{rva:X} is outside all PE sections")

    def assert_in_code(rva: int, label: str):
        assert cva <= rva < cva + len(code), f"{label} at 0x{rva:X} is outside primary code section"

    def assert_in_rdata(rva: int, label: str):
        assert rva_rd <= rva < rva_rd + len(rdata), f"{label} at 0x{rva:X} is outside read-only data section"

    def check(name: str, fn):
        nonlocal passed, failed
        try:
            fn()
            passed += 1
            print(f"[PASS] tests/verify_flow_aobs.py::{name}")
        except Exception as exc:
            failed += 1
            print(f"[FAIL] tests/verify_flow_aobs.py::{name} -> {exc}")

    def test_core_writable_globals_aobs_resolve_uniquely():
        o_gc = find_unique(code, cva, "48 8B 05 ?? ?? ?? ?? 48 8B 88 C8 00 00 00 48 8B 01 48 8D 4D 80 48 89 4C 24 70 C7 44 24 78 00 00 00 00")
        assert_writable(rip_rel(code, cva, o_gc, 3, 7), "g_game_client")

        o_cn = find_unique(code, cva, "45 33 FF 4C 89 3D ?? ?? ?? ?? 48 8D 8B 20 01 00 00 E8 ?? ?? ?? ?? 90 48 8B 8B 18 01 00 00")
        assert_writable(rip_rel(code, cva, o_cn + 3, 3, 7), "g_client_net")

        o_tw = find_unique(code, cva, "41 B8 78 4B 5A E4 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 90 48 8D 05 ?? ?? ?? ?? 48 89 05 ?? ?? ?? ?? 48 89 3D ?? ?? ?? ??")
        assert_writable(rip_rel(code, cva, o_tw + 33, 3, 7), "WorkerThreadOverride")

        o_al = find_unique(code, cva, "80 3D ?? ?? ?? ?? 00 74 3A 48 8B 47 68 48 8B 48 20 44 0F B6 81 F0 02 00 00 41 80 F8 0F 0F 94 C1")
        assert_writable(rip_rel(code, cva, o_al, 2, 7), "UnthrottledActorLogin")

        o_sm = find_unique(code, cva, "44 0F B6 3D ?? ?? ?? ?? 45 84 FF 4C 63 25 ?? ?? ?? ?? 75 0A 49 BC FF FF FF FF FF FF FF 7F")
        assert_writable(rip_rel(code, cva, o_sm, 4, 8), "StaticMeshBudgetEnable")
        assert_writable(rip_rel(code, cva, o_sm + 11, 3, 7), "StaticMeshBudget")

        o_tx = find_unique(code, cva, "80 3D ?? ?? ?? ?? 00 74 0D 48 63 3D ?? ?? ?? ?? 48 89 7D B0 EB 0E 48 B8 FF FF FF FF FF FF FF 7F")
        tx_en_rva = rip_rel(code, cva, o_tx, 2, 7)
        assert_writable(tx_en_rva, "TextureBudgetEnable")
        assert_writable(rip_rel(code, cva, o_tx + 9, 3, 7), "TextureBudget")

        o_tb = find_unique(
            code,
            cva,
            "38 1D ?? ?? ?? ?? 74 2C "
            "44 8B 35 ?? ?? ?? ?? 45 85 F6 44 0F 48 F3 "
            "44 8B 25 ?? ?? ?? ?? 45 85 E4 44 0F 48 E3 "
            "8B 3D ?? ?? ?? ?? 85 FF 0F 48 FB 89 7D 50 EB 0D "
            "41 BE FF FF FF FF 45 8B E6 44 89 75 50",
        )
        assert rip_rel(code, cva, o_tb, 2, 6) == tx_en_rva, "TextureBatchCaps enable flag must match TextureBudgetEnable"
        assert_writable(rip_rel(code, cva, o_tb + 22, 3, 7), "TextureBatchCapA")
        assert_writable(rip_rel(code, cva, o_tb + 36, 2, 6), "TextureBatchCapB")

        o_ba = find_unique(code, cva, "48 8B 03 B2 01 48 8B CB FF 50 20 4C 63 25 ?? ?? ?? ?? 4C 89 74 24 48 48 8D 4C 24 48 FF 15")
        assert_writable(rip_rel(code, cva, o_ba + 11, 3, 7), "ActorBudgetA")

        o_bb = find_unique(code, cva, "48 89 5D 80 48 89 5C 24 48 48 63 05 ?? ?? ?? ?? 48 89 45 90 48 89 5D 98 48 8D 4D 98 FF 15")
        assert_writable(rip_rel(code, cva, o_bb + 9, 3, 7), "ActorBudgetB")

    def test_loading_and_diagnostic_aobs_resolve_uniquely():
        o_lm = find_unique(code, cva, "48 8B 05 ?? ?? ?? ?? 48 8B 48 10 80 B9 ?? ?? ?? ?? ?? 73 04 B0 01 EB 42 48 8B 47 08")
        st_off = struct.unpack_from("<I", code, o_lm + 13)[0]
        term = code[o_lm + 17]
        assert st_off == 0x254, f"Expected loading state offset 0x254, got 0x{st_off:X}"
        assert term == 25, f"Expected terminal loading state 25, got {term}"

        o_rl = find_unique(code, cva, "48 8D 05 ?? ?? ?? ?? 48 89 03 EB 03 49 8B ?? 48 8B 4F 38 48 3B D9 74 16")
        assert_in_rdata(rip_rel(code, cva, o_rl, 3, 7), "ResourceLoader::vftable")

        o_s10 = find_unique(code, cva, "83 B9 ?? ?? ?? ?? FF 74 10 80 B9 ?? ?? ?? ?? 02 73 07 32 C0 E9 ?? ?? ?? ??")
        o_s21 = find_unique(code, cva, "83 B9 ?? ?? ?? ?? FF 74 ?? 80 B9 ?? ?? ?? ?? 03 73 ?? 32 C0 48 83 C4")
        id10 = struct.unpack_from("<I", code, o_s10 + 2)[0]
        ph10 = struct.unpack_from("<I", code, o_s10 + 11)[0]
        id21 = struct.unpack_from("<I", code, o_s21 + 2)[0]
        ph21 = struct.unpack_from("<I", code, o_s21 + 11)[0]
        assert id10 == id21 == 0x26C, f"Expected LoadingManager seq_id_offset 0x26C, got 0x{id10:X}/0x{id21:X}"
        assert ph10 == ph21 == 0x268, f"Expected LoadingManager seq_phase_offset 0x268, got 0x{ph10:X}/0x{ph21:X}"

        o_pso = find_unique(code, cva, "C5 F3 5E F0 C5 FA 10 05 ?? ?? ?? ?? C5 4B 5C 07 C5 FA 5A C0 C5 FB 58 CA C5 EB 5E F9 FF 15 ?? ?? ?? ?? 80 BB ?? ?? ?? ?? 00")
        assert_writable(rip_rel(code, cva, o_pso + 4, 4, 8), "Stage22_PsoHoldFloat")

        o_t13 = find_unique(code, cva, "C6 87 ?? ?? ?? ?? 0D E9 ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? 48 8B 01 33 D2 FF 90 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ??")
        o_t16 = find_unique(code, cva, "48 8B 89 ?? ?? ?? ?? 48 8B 01 33 D2 FF 90 ?? ?? ?? ?? 84 C0 74 CA 80 BD ?? ?? ?? ?? 00 75 2B")
        st13 = struct.unpack_from("<I", code, o_t13 + 2)[0]
        tm13 = struct.unpack_from("<I", code, o_t13 + 15)[0]
        vo13 = struct.unpack_from("<I", code, o_t13 + 26)[0]
        tm16 = struct.unpack_from("<I", code, o_t16 + 3)[0]
        vo16 = struct.unpack_from("<I", code, o_t16 + 14)[0]
        fl16 = struct.unpack_from("<I", code, o_t16 + 24)[0]
        assert st13 == 0x254, f"Expected Stage 13 loading state offset 0x254, got 0x{st13:X}"
        assert fl16 == st_off + 5 == 0x259, f"Expected Stage 16 loading flags offset 0x259, got 0x{fl16:X}"
        assert tm13 == tm16 == 0x188, f"Expected terrain manager offset 0x188, got 0x{tm13:X}/0x{tm16:X}"
        assert vo13 == vo16 == 0x288, f"Expected isTerrainReady vtable offset 0x288, got 0x{vo13:X}/0x{vo16:X}"

        o_slm = find_unique(code, cva, "8B 95 ?? ?? ?? ?? 48 8B 8D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 0F 85 ?? ?? ?? ?? 48 8D 54 24 38")
        o_sarr = find_unique(code, cva, "8B 51 ?? 33 FF 8B CF 85 D2 74 2A 4C 8B 46 ?? 8B C1 49 8B 04 C0 48 85 C0 74 15 40 38 B8 ?? ?? ?? ?? 74 0C 39 A8 ?? ?? ?? ??")
        o_sspd = find_unique(code, cva, "80 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? C5 F2 59 81 ?? ?? ?? ?? C5 FA 58 B1 ?? ?? ?? ??")
        sid_lm = struct.unpack_from("<I", code, o_slm + 2)[0]
        smgr_off = struct.unpack_from("<I", code, o_slm + 9)[0]
        cnt_off = code[o_sarr + 2]
        ptr_off = code[o_sarr + 14]
        act_a = struct.unpack_from("<I", code, o_sarr + 29)[0]
        hdl_off = struct.unpack_from("<I", code, o_sarr + 37)[0]
        act_b = struct.unpack_from("<I", code, o_sspd + 2)[0]
        spd_off = struct.unpack_from("<I", code, o_sspd + 43)[0]
        assert sid_lm == 0x26C, f"Expected Stage 22 seq_id_offset 0x26C, got 0x{sid_lm:X}"
        assert smgr_off == 0x1F0, f"Expected seq_mgr_offset 0x1F0, got 0x{smgr_off:X}"
        assert cnt_off == 0x60 and ptr_off == 0x58, f"Expected SequenceManager active array 0x60/0x58, got 0x{cnt_off:X}/0x{ptr_off:X}"
        assert act_a == act_b == 0x1F1, f"Expected Sequencer isActive offset 0x1F1, got 0x{act_a:X}/0x{act_b:X}"
        assert hdl_off == 0x1F8 and spd_off == 0x1EC, f"Expected Sequencer handle/playSpeed 0x1F8/0x1EC, got 0x{hdl_off:X}/0x{spd_off:X}"

        o_ff = find_unique(
            code,
            cva,
            "80 B9 ?? ?? ?? ?? 01 48 8B D9 75 17 E8 ?? ?? ?? ?? 84 C0 74 0E "
            "C5 FA 10 05 ?? ?? ?? ?? 48 83 C4 20 5B C3 "
            "48 8B 8B ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? "
            "BA ?? ?? ?? ?? 48 8B 48 ?? 48 85 C9 48 8D 41 ?? 48 0F 44 C2 "
            "BA ?? ?? ?? ?? 48 8B 08 48 85 C9 48 8D 81 ?? ?? ?? ?? 48 0F 44 C2 C5 FA 10 00",
        )
        assert_writable(rip_rel(code, cva, o_ff + 21, 4, 8), "Cinema_FastForwardOverrideFloat")
        assert struct.unpack_from("<I", code, o_ff + 38)[0] == 0x12B8
        assert struct.unpack_from("<I", code, o_ff + 47)[0] == 0xC0
        assert code[o_ff + 59] == 0x68
        assert code[o_ff + 66] == 0x78
        assert struct.unpack_from("<I", code, o_ff + 85)[0] == 0x6D0

        o_act = find_unique(code, cva, "48 8B 05 ?? ?? ?? ?? 48 8B 48 ?? 44 38 A1 ?? ?? ?? ?? 74 71 C5 F8 2F F0 72 6B")
        assert_writable(rip_rel(code, cva, o_act, 3, 7), "CinemaFF_g_game_client")
        assert code[o_act + 10] == 0x20
        assert struct.unpack_from("<I", code, o_act + 14)[0] == 0x10B4

        o_l10n = find_unique(code, cva, "8B 41 18 48 8B 0D ?? ?? ?? ?? 3B 41 60 72 08 48 8D 05 ?? ?? ?? ?? C3")
        assert_writable(rip_rel(code, cva, o_l10n + 3, 3, 7), "g_l10n_mgr")

        o_kn = find_unique(code, cva, "0F B7 97 88 01 00 00 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 4C 8B 0D ?? ?? ?? ?? 48 85 C0 4C 0F 45 C8")
        assert_writable(rip_rel(code, cva, o_kn + 7, 3, 7), "g_knowledge_info_mgr")

        o_nd = find_unique(code, cva, "C8 8B 01 89 45 B7 8B D3 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 85 C0 48 0F 45 C8 8B 01")
        assert_writable(rip_rel(code, cva, o_nd + 8, 3, 7), "g_node_info_mgr")

    def test_dist_binary_zero_patch_imports_and_clean_load_unload():
        asi_path = os.path.join(dist_dir, "NaxFlow.asi")
        assert os.path.isfile(asi_path), f"Missing built binary: {asi_path}"
        funcs_by_dll, dlls = load_pe_imports_with_funcs(asi_path)
        for bad_crt in ("vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll", "ucrtbase.dll"):
            assert bad_crt not in dlls, f"Dynamic CRT import found: {bad_crt}"
        all_funcs = {fn for fns in funcs_by_dll.values() for fn in fns}
        # Note: MSVC static CRT (/MT) internally references VirtualProtect in its own startup;
        # verify_invariants.py enforces zero VirtualProtect references across all src/flow sources.
        for forbidden in (
            "VirtualProtectEx",
            "WriteProcessMemory",
            "SuspendThread",
            "RegisterHotKey",
            "AddVectoredExceptionHandler",
            "SetProcessWorkingSetSize",
            "CreateToolhelp32Snapshot",
        ):
            assert forbidden not in all_funcs, f"Forbidden API imported by NaxFlow.asi: {forbidden}"

        # Load and unload NaxFlow.asi inside python.exe (non-CrimsonDesert.exe host): must skip init cleanly.
        tmp_dir = tempfile.mkdtemp(prefix="nax_flow_load_")
        try:
            tmp_asi = os.path.join(tmp_dir, "NaxFlow.asi")
            shutil.copy2(asi_path, tmp_asi)
            kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
            kernel32.LoadLibraryW.restype = ctypes.c_void_p
            kernel32.FreeLibrary.argtypes = [ctypes.c_void_p]
            h = kernel32.LoadLibraryW(tmp_asi)
            assert h, f"LoadLibraryW failed with error {ctypes.get_last_error()}"
            assert kernel32.FreeLibrary(h), "FreeLibrary failed"
            assert not os.path.exists(os.path.join(tmp_dir, "NaxFlow.log")), "Must not spawn worker in non-game host"
        finally:
            shutil.rmtree(tmp_dir, ignore_errors=True)

    def test_mfplat_proxy_static_crt_and_real_media_foundation_skip():
        mf_path = os.path.join(dist_dir, "mfplat.dll")
        assert os.path.isfile(mf_path), f"Missing built mfplat proxy: {mf_path}"
        funcs_by_dll, dlls = load_pe_imports_with_funcs(mf_path)
        for bad_crt in ("vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll", "ucrtbase.dll"):
            assert bad_crt not in dlls, f"Dynamic CRT import found in mfplat.dll: {bad_crt}"
        all_funcs = {fn for fns in funcs_by_dll.values() for fn in fns}
        for forbidden in (
            "VirtualProtectEx",
            "WriteProcessMemory",
            "SuspendThread",
            "RegisterHotKey",
            "AddVectoredExceptionHandler",
        ):
            assert forbidden not in all_funcs, f"Forbidden API imported by mfplat.dll: {forbidden}"

        raw_mf = open(mf_path, "rb").read().lower()
        assert b".pdb" not in raw_mf, "PDB path leak found in mfplat.dll"

        # Load dist/mfplat.dll directly and verify real Media Foundation startup-video replacement + disarm.
        import ctypes.wintypes as wt

        ole32 = ctypes.WinDLL("ole32")
        mfreadwrite = ctypes.WinDLL("mfreadwrite")
        proxy = ctypes.WinDLL(mf_path)

        ole32.CoInitializeEx(None, 0)
        assert proxy.MFStartup(0x00020070, 0) == 0, "Proxy MFStartup failed"

        proxy.NaxMfPlat_SetStartupSkip.argtypes = [ctypes.c_int]
        proxy.NaxMfPlat_GetSkipStats.argtypes = [
            ctypes.POINTER(ctypes.c_uint32),
            ctypes.POINTER(ctypes.c_uint64),
            ctypes.POINTER(ctypes.c_uint32),
            ctypes.c_uint32,
        ]
        proxy.NaxMfPlat_SetStartupSkip(1)

        p_stream = ctypes.c_void_p()
        assert ole32.CreateStreamOnHGlobal(None, True, ctypes.byref(p_stream)) == 0
        p_bs = ctypes.c_void_p()
        assert proxy.MFCreateMFByteStreamOnStream(p_stream, ctypes.byref(p_bs)) == 0

        # Write a synthetic 100 KB MP4-header buffer; proxy must swap it with the valid 1-frame blank MP4.
        fake_mp4 = b"\x00\x00\x00\x20ftypisom" + (b"\x00" * (100000 - 12))
        vt = ctypes.cast(p_bs, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
        WriteFn = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_void_p, ctypes.c_char_p, wt.ULONG, ctypes.POINTER(wt.ULONG))
        written = wt.ULONG(0)
        hr = WriteFn(vt[12])(p_bs, fake_mp4, len(fake_mp4), ctypes.byref(written))
        assert hr == 0 and written.value == len(fake_mp4), f"Proxy Write failed: hr=0x{hr & 0xFFFFFFFF:08X} written={written.value}"

        cnt = ctypes.c_uint32(0)
        saved = ctypes.c_uint64(0)
        sizes = (ctypes.c_uint32 * 4)()
        proxy.NaxMfPlat_GetSkipStats(ctypes.byref(cnt), ctypes.byref(saved), sizes, 4)
        assert cnt.value == 1, f"Expected 1 skipped video, got {cnt.value}"
        assert sizes[0] == len(fake_mp4), f"Expected recorded size {len(fake_mp4)}, got {sizes[0]}"
        assert saved.value > 90000, f"Expected >90000 saved bytes, got {saved.value}"

        # Confirm null out-parameter preserves standard E_POINTER behavior.
        hr_null = proxy.MFCreateMFByteStreamOnStream(p_stream, None)
        assert hr_null != 0, "Null ppByteStream must return error HRESULT"

        # Confirm COM identity on IMFByteStream and IMFAttributes (QI back to IUnknown must return same pointer).
        QiFn = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_void_p, ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p))
        iid_iunk = struct.pack("<IHH8B", 0x00000000, 0x0000, 0x0000, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46)
        iid_mfattr = struct.pack("<IHH8B", 0x2CD2D921, 0xC447, 0x44A7, 0xA1, 0x3C, 0x4A, 0xDA, 0xBA, 0xFC, 0x24, 0x7E)
        u1 = ctypes.c_void_p()
        assert QiFn(vt[0])(p_bs, iid_iunk, ctypes.byref(u1)) == 0
        a1 = ctypes.c_void_p()
        if QiFn(vt[0])(p_bs, iid_mfattr, ctypes.byref(a1)) == 0 and a1.value:
            vt_a = ctypes.cast(a1, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
            u2 = ctypes.c_void_p()
            assert QiFn(vt_a[0])(a1, iid_iunk, ctypes.byref(u2)) == 0
            assert u1.value == u2.value, f"COM identity broken: IUnknown from IMFByteStream (0x{u1.value:X}) != from IMFAttributes (0x{u2.value:X})"
            ReleaseFn_tmp = ctypes.WINFUNCTYPE(wt.ULONG, ctypes.c_void_p)
            ReleaseFn_tmp(vt_a[2])(a1)
            vt_u2 = ctypes.cast(u2, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
            ReleaseFn_tmp(vt_u2[2])(u2)
        ReleaseFn_u1 = ctypes.WINFUNCTYPE(wt.ULONG, ctypes.c_void_p)
        vt_u1 = ctypes.cast(u1, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
        ReleaseFn_u1(vt_u1[2])(u1)

        # Confirm real Windows Media Foundation decodes the substituted 1-frame blank MP4 with S_OK.
        p_reader = ctypes.c_void_p()
        hr_r = mfreadwrite.MFCreateSourceReaderFromByteStream(p_bs, None, ctypes.byref(p_reader))
        assert hr_r == 0 and p_reader.value, f"MFCreateSourceReaderFromByteStream failed: 0x{hr_r & 0xFFFFFFFF:08X}"

        # Disarm startup skip and confirm subsequent writes pass through untouched.
        proxy.NaxMfPlat_SetStartupSkip(0)
        p_stream2 = ctypes.c_void_p()
        assert ole32.CreateStreamOnHGlobal(None, True, ctypes.byref(p_stream2)) == 0
        p_bs2 = ctypes.c_void_p()
        assert proxy.MFCreateMFByteStreamOnStream(p_stream2, ctypes.byref(p_bs2)) == 0
        vt2 = ctypes.cast(p_bs2, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
        written2 = wt.ULONG(0)
        assert WriteFn(vt2[12])(p_bs2, fake_mp4, len(fake_mp4), ctypes.byref(written2)) == 0
        proxy.NaxMfPlat_GetSkipStats(ctypes.byref(cnt), ctypes.byref(saved), sizes, 4)
        assert cnt.value == 1, f"Disarmed proxy must not skip videos, got count={cnt.value}"

        ReleaseFn = ctypes.WINFUNCTYPE(wt.ULONG, ctypes.c_void_p)
        for p in (p_reader, p_bs, p_stream, p_bs2, p_stream2):
            v = ctypes.cast(p, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
            ReleaseFn(v[2])(p)
        proxy.MFShutdown()

    check("core_writable_globals_aobs_resolve_uniquely", test_core_writable_globals_aobs_resolve_uniquely)
    check("loading_and_diagnostic_aobs_resolve_uniquely", test_loading_and_diagnostic_aobs_resolve_uniquely)
    check("dist_binary_zero_patch_imports_and_clean_load_unload", test_dist_binary_zero_patch_imports_and_clean_load_unload)
    check("mfplat_proxy_static_crt_and_real_media_foundation_skip", test_mfplat_proxy_static_crt_and_real_media_foundation_skip)

    print(f"Nax-Flow offline verification: {passed} passed, {failed} failed.")
    return 1 if failed else 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: verify_flow_aobs.py <path-to-CrimsonDesert.exe>")
        sys.exit(2)
    sys.exit(run_all(sys.argv[1]))
