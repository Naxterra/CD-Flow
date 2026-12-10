#include "flow_game_api.h"

#include "../common/aob_scanner.h"
#include "../common/logger.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <vector>

namespace nax::flow {

namespace {

constexpr size_t kPazHeaderPrewarmBytes = 256u * 1024u;
constexpr size_t kPrewarmChunkBytes = 256u * 1024u;
constexpr float kFastPsoHoldTargetSec = 0.05f;
constexpr size_t kMaxTerrainVtableSlots = 512;
constexpr size_t kInfoEntryStride = 0x30;

struct InfoMgrView {
    const uint8_t* arr = nullptr;
    uint32_t count = 0;
};

struct L10nPoolView {
    const char* buf = nullptr;
    uint32_t size = 0;
};

bool seh_get_info_mgr_view(void** global_ptr, InfoMgrView& out) noexcept {
    out = InfoMgrView{};
    __try {
        if (!global_ptr) return false;
        const auto* mgr = reinterpret_cast<const uint8_t*>(*global_ptr);
        if (!mgr) return false;
        const auto* arr = *reinterpret_cast<const uint8_t* const*>(mgr + 0x18);
        const uint32_t cnt = *reinterpret_cast<const uint32_t*>(mgr + 0x20);
        if (!arr || cnt == 0 || cnt > 200000u) return false;
        out.arr = arr;
        out.count = cnt;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = InfoMgrView{};
        return false;
    }
}

bool seh_read_info_entry(const InfoMgrView& view, uint32_t idx, uint32_t& out_key,
    const uint8_t*& out_name_obj, const uint8_t*& out_info_ptr) noexcept {
    out_key = 0;
    out_name_obj = nullptr;
    out_info_ptr = nullptr;
    if (!view.arr || idx >= view.count) return false;
    __try {
        const uint8_t* e = view.arr + static_cast<size_t>(idx) * kInfoEntryStride;
        out_key = *reinterpret_cast<const uint32_t*>(e + 0x00);
        out_name_obj = *reinterpret_cast<const uint8_t* const*>(e + 0x08);
        out_info_ptr = *reinterpret_cast<const uint8_t* const*>(e + 0x20);
        return out_info_ptr != nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool seh_read_pa_string(const uint8_t* str_obj, char* buf, size_t buf_cap, size_t& out_len) noexcept {
    out_len = 0;
    if (!str_obj || !buf || buf_cap == 0) return false;
    buf[0] = '\0';
    __try {
        const char* p = *reinterpret_cast<const char* const*>(str_obj + 0x00);
        const uint32_t len = *reinterpret_cast<const uint32_t*>(str_obj + 0x08);
        if (!p || len == 0 || len > 4096u) return false;
        const size_t copy_len = (len < buf_cap - 1) ? len : (buf_cap - 1);
        std::memcpy(buf, p, copy_len);
        buf[copy_len] = '\0';
        out_len = copy_len;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        buf[0] = '\0';
        out_len = 0;
        return false;
    }
}

bool seh_get_l10n_pool(void** g_l10n_mgr, L10nPoolView& out) noexcept {
    out = L10nPoolView{};
    __try {
        if (!g_l10n_mgr) return false;
        const auto* mgr = reinterpret_cast<const uint8_t*>(*g_l10n_mgr);
        if (!mgr) return false;
        const char* buf = *reinterpret_cast<const char* const*>(mgr + 0x58);
        const uint32_t sz = *reinterpret_cast<const uint32_t*>(mgr + 0x60);
        if (!buf || sz == 0 || sz > 64u * 1024u * 1024u) return false;
        out.buf = buf;
        out.size = sz;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = L10nPoolView{};
        return false;
    }
}

bool seh_read_loc_string(const L10nPoolView& pool, const uint8_t* loc_obj, char* out_buf, size_t cap, size_t& out_len) noexcept {
    out_len = 0;
    if (!out_buf || cap == 0) return false;
    out_buf[0] = '\0';
    if (!pool.buf || !loc_obj) return false;
    __try {
        const uint32_t off = *reinterpret_cast<const uint32_t*>(loc_obj + 0x18);
        if (off >= pool.size) return false;
        const char* src = pool.buf + off;
        const size_t max_scan = std::min<size_t>(cap - 1, static_cast<size_t>(pool.size - off));
        size_t n = 0;
        while (n < max_scan && src[n] != '\0') {
            out_buf[n] = src[n];
            ++n;
        }
        out_buf[n] = '\0';
        out_len = n;
        return n > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out_buf[0] = '\0';
        out_len = 0;
        return false;
    }
}

bool seh_read_knowledge_node_loc(const InfoMgrView& kn_view, uint32_t kn_idx,
    const uint8_t*& out_name_obj, const uint8_t*& out_image_obj,
    const uint8_t*& out_loc_title, const uint8_t*& out_loc_desc) noexcept {
    out_name_obj = nullptr;
    out_image_obj = nullptr;
    out_loc_title = nullptr;
    out_loc_desc = nullptr;
    uint32_t kkey = 0;
    const uint8_t* kip = nullptr;
    if (!seh_read_info_entry(kn_view, kn_idx, kkey, out_name_obj, kip)) {
        return false;
    }
    __try {
        const auto* detail_ptr = *reinterpret_cast<const uint8_t* const*>(kip + 0x98);
        if (detail_ptr) {
            out_image_obj = *reinterpret_cast<const uint8_t* const*>(detail_ptr + 0xA0);
            out_loc_title = *reinterpret_cast<const uint8_t* const*>(detail_ptr + 0xA8);
            out_loc_desc = *reinterpret_cast<const uint8_t* const*>(detail_ptr + 0xC8);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool seh_read_node_pos(const InfoMgrView& nodes, uint32_t node_idx,
    const uint8_t*& out_name_obj, uint16_t& out_kn_idx, float& out_x, float& out_y, float& out_z) noexcept {
    out_name_obj = nullptr;
    out_kn_idx = 0xFFFFu;
    out_x = out_y = out_z = 0.0f;
    uint32_t nkey = 0;
    const uint8_t* nip = nullptr;
    if (!seh_read_info_entry(nodes, node_idx, nkey, out_name_obj, nip)) {
        return false;
    }
    __try {
        out_kn_idx = *reinterpret_cast<const uint16_t*>(nip + 0x1A);
        out_x = *reinterpret_cast<const float*>(nip + 0x34);
        out_y = *reinterpret_cast<const float*>(nip + 0x38);
        out_z = *reinterpret_cast<const float*>(nip + 0x3C);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool is_ptr_readable(const void* ptr, size_t size) noexcept;

bool seh_read_loading_target_pos(const ResolvedFlowSymbols& syms, float& out_x, float& out_y, float& out_z) noexcept {
    out_x = out_y = out_z = 0.0f;
    __try {
        if (!syms.g_game_client || !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return false;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x60, sizeof(void*))) {
            return false;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm || !is_ptr_readable(lm + syms.loading_dest_pos_offset, sizeof(float) * 3u)) {
            return false;
        }
        out_x = *reinterpret_cast<const float*>(lm + syms.loading_dest_pos_offset);
        out_y = *reinterpret_cast<const float*>(lm + syms.loading_dest_pos_offset + 4u);
        out_z = *reinterpret_cast<const float*>(lm + syms.loading_dest_pos_offset + 8u);
        return is_valid_world_coord(out_x, out_y, out_z);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out_x = out_y = out_z = 0.0f;
        return false;
    }
}

bool seh_read_player_world_pos(const ResolvedFlowSymbols& syms, float& out_x, float& out_y, float& out_z) noexcept {
    out_x = out_y = out_z = 0.0f;
    __try {
        if (!syms.g_game_client || !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return false;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x30, sizeof(void*))) {
            return false;
        }
        const auto* actor_mgr = *reinterpret_cast<const uint8_t* const*>(gc + 0x30);
        if (!actor_mgr || !is_ptr_readable(actor_mgr + 0x50, sizeof(void*))) {
            return false;
        }
        const auto* self_player = *reinterpret_cast<const uint8_t* const*>(actor_mgr + 0x50);
        if (!self_player || !is_ptr_readable(self_player + 0x68, sizeof(void*))) {
            return false;
        }
        const auto* comps = *reinterpret_cast<const uint8_t* const*>(self_player + 0x68);
        if (!comps || !is_ptr_readable(comps + 0x1A0, sizeof(void*))) {
            return false;
        }
        const auto* tf = *reinterpret_cast<const uint8_t* const*>(comps + 0x1A0);
        if (!tf || !is_ptr_readable(tf + 0x3DC, 1) || tf[0x3DC] != 0u) {
            return false;
        }
        if (is_ptr_readable(tf + 0x29C, sizeof(float) * 3u)) {
            out_x = *reinterpret_cast<const float*>(tf + 0x29C);
            out_y = *reinterpret_cast<const float*>(tf + 0x2A0);
            out_z = *reinterpret_cast<const float*>(tf + 0x2A4);
            if (is_valid_world_coord(out_x, out_y, out_z)) {
                return true;
            }
        }
        if (is_ptr_readable(tf + 0x1BC, sizeof(float) * 3u)) {
            out_x = *reinterpret_cast<const float*>(tf + 0x1BC);
            out_y = *reinterpret_cast<const float*>(tf + 0x1C0);
            out_z = *reinterpret_cast<const float*>(tf + 0x1C4);
            if (is_valid_world_coord(out_x, out_y, out_z)) {
                return true;
            }
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out_x = out_y = out_z = 0.0f;
        return false;
    }
}

std::string to_lower_ascii_str(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return s;
}

std::wstring utf8_to_wide_str(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int needed = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

using IsTerrainReadyFn = uint8_t(__fastcall*)(void* self, uint8_t flag);

std::atomic<bool> g_allow_pass1_terrain_skip{false};
std::atomic<uint8_t> g_pass1_last_skipped_stage{0};
std::atomic<uint32_t> g_pass1_terrain_skips{0};
std::atomic<uintptr_t> g_orig_terrain_ready_fn{0};
std::atomic<void* const*> g_hook_game_client_ptr{nullptr};
std::atomic<uint32_t> g_hook_loading_state_off{0x254};

std::mutex g_cloned_vt_mu;
std::vector<uintptr_t*> g_cloned_vt_allocs;

bool is_ptr_in_module(uintptr_t addr, uintptr_t base, uint32_t image_size) noexcept {
    return addr >= base && addr < (base + static_cast<uintptr_t>(image_size));
}

bool is_in_range(uintptr_t addr, uintptr_t base, size_t size) noexcept {
    return base != 0 && size != 0 && addr >= base && (addr - base) < size;
}

bool is_executable_code_ptr(uintptr_t va) noexcept {
    if (va < 0x10000) {
        return false;
    }
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(va), &mbi, sizeof(mbi)) != sizeof(mbi)) {
        return false;
    }
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
        return false;
    }
    const DWORD prot = mbi.Protect & 0xFFu;
    return prot == PAGE_EXECUTE || prot == PAGE_EXECUTE_READ ||
           prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY;
}

bool is_module_code_ptr(uintptr_t va, const ResolvedFlowSymbols& syms) noexcept {
    if (is_in_range(va, syms.code_base, syms.code_size)) {
        return true;
    }
    return is_ptr_in_module(va, syms.module_base, syms.image_size) && is_executable_code_ptr(va);
}

bool is_span_accessible(const void* addr, size_t len, bool require_write) noexcept {
    if (!addr || len == 0) {
        return false;
    }
    const uintptr_t start = reinterpret_cast<uintptr_t>(addr);
    if (start + len < start) {
        return false;
    }
    uintptr_t cur = start;
    const uintptr_t end = start + len;
    while (cur < end) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<const void*>(cur), &mbi, sizeof(mbi)) != sizeof(mbi)) {
            return false;
        }
        if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0) {
            return false;
        }
        const DWORD prot = mbi.Protect & 0xFFu;
        const bool ok_prot = require_write
            ? (prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
               prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY)
            : (prot == PAGE_READONLY || prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
               prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY);
        if (!ok_prot) {
            return false;
        }
        const uintptr_t reg_end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (reg_end <= cur) {
            return false;
        }
        cur = reg_end;
    }
    return true;
}

bool is_ptr_writable(const void* addr, size_t len) noexcept {
    return is_span_accessible(addr, len, true);
}

bool is_ptr_readable(const void* addr, size_t len) noexcept {
    return is_span_accessible(addr, len, false);
}

bool seh_read_loading_and_world(
    const ResolvedFlowSymbols& syms,
    uint8_t& out_loading_state,
    bool& out_world_entered,
    uint8_t& out_ui_phase) noexcept {
    out_loading_state = 0;
    out_world_entered = false;
    out_ui_phase = 0xFF;
    __try {
        if (!syms.g_game_client || !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return false;
        }
        const auto* game_client = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!game_client || !is_ptr_readable(game_client, 0x90)) {
            return false;
        }

        const auto* loading_mgr = *reinterpret_cast<const uint8_t* const*>(game_client + 0x60);
        if (loading_mgr && is_ptr_readable(loading_mgr + syms.loading_state_offset, 1)) {
            out_loading_state = loading_mgr[syms.loading_state_offset];
        }

        const auto* ui_phase_mgr = *reinterpret_cast<const uint8_t* const*>(game_client + 0x78);
        if (ui_phase_mgr && is_ptr_readable(ui_phase_mgr + 0x32, 1)) {
            out_ui_phase = ui_phase_mgr[0x32];
        }

        const auto* actor_mgr = *reinterpret_cast<const uint8_t* const*>(game_client + 0x30);
        if (syms.g_client_net && is_ptr_readable(syms.g_client_net, sizeof(void*))) {
            const auto* client_net = reinterpret_cast<const uint8_t*>(*syms.g_client_net);
            if (client_net && is_ptr_readable(client_net + 0x112, 1) && client_net[0x112] != 0 &&
                actor_mgr && is_ptr_readable(actor_mgr + 0x50, sizeof(void*))) {
                const void* self_player = *reinterpret_cast<void* const*>(actor_mgr + 0x50);
                if (self_player != nullptr) {
                    out_world_entered = true;
                }
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool seh_try_skip_phase_wait(const ResolvedFlowSymbols& syms, uint8_t& out_skipped_stage) noexcept {
    out_skipped_stage = 0;
    if (!syms.seq_wait_offsets_verified || !syms.g_game_client) {
        return false;
    }
    __try {
        if (!is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return false;
        }
        const auto* game_client = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!game_client || !is_ptr_readable(game_client + 0x60, sizeof(void*))) {
            return false;
        }
        auto* loading_mgr = *reinterpret_cast<uint8_t* const*>(game_client + 0x60);
        if (!loading_mgr ||
            !is_ptr_readable(loading_mgr + syms.loading_state_offset, 1) ||
            !is_ptr_readable(loading_mgr + syms.seq_id_offset, sizeof(int32_t)) ||
            !is_ptr_writable(loading_mgr + syms.seq_phase_offset, 1)) {
            return false;
        }
        // Re-read live loading stage right before mutating so a stale snapshot never writes during teardown.
        const uint8_t live_stage = loading_mgr[syms.loading_state_offset];
        const int32_t seq_id = *reinterpret_cast<const int32_t*>(loading_mgr + syms.seq_id_offset);
        const uint8_t seq_phase = loading_mgr[syms.seq_phase_offset];
        if (!should_skip_loading_phase_wait(live_stage, seq_id, seq_phase)) {
            return false;
        }
        const uint8_t req_phase = required_loading_sequence_phase(live_stage);
        if (req_phase == 0u) {
            return false;
        }
        // Advance only to the minimum threshold for the current stage while leaving seq_id untouched for native teardown.
        loading_mgr[syms.seq_phase_offset] = req_phase;
        out_skipped_stage = live_stage;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uint8_t seh_read_live_loading_stage(void* const* game_client_ptr, uint32_t state_off) noexcept {
    __try {
        if (!game_client_ptr) {
            return 0;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*game_client_ptr);
        if (!gc) {
            return 0;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm) {
            return 0;
        }
        return lm[state_off];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

uint8_t __fastcall terrain_ready_hook(void* self, uint8_t flag) {
    if (g_allow_pass1_terrain_skip.load(std::memory_order_acquire)) {
        const uint8_t live_stage = seh_read_live_loading_stage(
            g_hook_game_client_ptr.load(std::memory_order_acquire),
            g_hook_loading_state_off.load(std::memory_order_acquire));
        uint8_t prev = g_pass1_last_skipped_stage.load(std::memory_order_acquire);
        for (;;) {
            const Pass1TerrainHookDecision dec = evaluate_pass1_terrain_hook_call(true, flag, live_stage, prev);
            if (!dec.skip_call) {
                if (dec.disarm_hook) {
                    g_allow_pass1_terrain_skip.store(false, std::memory_order_release);
                }
                break;
            }
            if (g_pass1_last_skipped_stage.compare_exchange_weak(
                    prev, dec.next_last_skipped_stage, std::memory_order_acq_rel, std::memory_order_acquire)) {
                if (dec.disarm_hook) {
                    g_allow_pass1_terrain_skip.store(false, std::memory_order_release);
                }
                g_pass1_terrain_skips.fetch_add(1u, std::memory_order_relaxed);
                return 1u;
            }
        }
    }
    const uintptr_t orig_va = g_orig_terrain_ready_fn.load(std::memory_order_acquire);
    if (orig_va != 0) {
        return reinterpret_cast<IsTerrainReadyFn>(orig_va)(self, flag);
    }
    return 0u;
}

struct TerrainMgrProbe {
    void* obj = nullptr;
    uintptr_t* orig_vt = nullptr;
    uintptr_t rtti_col = 0;
    uintptr_t orig_fn = 0;
    size_t slot_count = 0;
    bool already_hooked = false;
};

bool seh_probe_terrain_mgr(
    const ResolvedFlowSymbols& syms,
    void* prev_obj,
    uintptr_t* prev_vt,
    TerrainMgrProbe& out) noexcept {
    out = TerrainMgrProbe{};
    __try {
        if (!syms.g_game_client || !syms.terrain_vcall_verified ||
            !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return false;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x60, sizeof(void*))) {
            return false;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm || !is_ptr_readable(lm + syms.terrain_mgr_offset, sizeof(void*))) {
            return false;
        }
        void* tm = *reinterpret_cast<void* const*>(lm + syms.terrain_mgr_offset);
        if (!tm || !is_ptr_writable(tm, sizeof(void*))) {
            return false;
        }
        auto* cur_vt = *reinterpret_cast<uintptr_t* const*>(tm);
        if (!cur_vt) {
            return false;
        }
        const size_t slot = syms.terrain_ready_voff / sizeof(uintptr_t);
        if (slot == 0 || slot >= kMaxTerrainVtableSlots) {
            return false;
        }
        if (tm == prev_obj && cur_vt == prev_vt) {
            out.obj = tm;
            out.orig_vt = cur_vt;
            out.already_hooked = true;
            return true;
        }
        const uintptr_t vt_va = reinterpret_cast<uintptr_t>(cur_vt);
        if (!is_ptr_in_module(vt_va, syms.module_base, syms.image_size)) {
            return false;
        }
        if (!is_ptr_readable(cur_vt - 1, (slot + 2) * sizeof(uintptr_t))) {
            return false;
        }
        for (size_t i = 0; i <= slot; ++i) {
            if (!is_module_code_ptr(cur_vt[i], syms)) {
                return false;
            }
        }
        const uintptr_t fn_va = cur_vt[slot];
        size_t count = slot + 1;
        for (size_t i = slot + 1; i < kMaxTerrainVtableSlots; ++i) {
            if (!is_ptr_readable(cur_vt + i, sizeof(uintptr_t))) {
                break;
            }
            if (!is_module_code_ptr(cur_vt[i], syms)) {
                break;
            }
            count = i + 1;
        }
        out.obj = tm;
        out.orig_vt = cur_vt;
        out.rtti_col = cur_vt[-1];
        out.orig_fn = fn_va;
        out.slot_count = count;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool seh_install_cloned_terrain_vtable(
    const TerrainMgrProbe& probe,
    size_t slot,
    uintptr_t* storage) noexcept {
    __try {
        storage[0] = probe.rtti_col;
        std::memcpy(storage + 1, probe.orig_vt, probe.slot_count * sizeof(uintptr_t));
        storage[probe.slot_count + 1] = 0;
        uintptr_t* cloned_vt = storage + 1;
        cloned_vt[slot] = reinterpret_cast<uintptr_t>(&terrain_ready_hook);
        void* prev = InterlockedCompareExchangePointer(
            reinterpret_cast<void* volatile*>(probe.obj),
            cloned_vt,
            probe.orig_vt);
        return prev == probe.orig_vt;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

struct Stage13SubGateDiag {
    bool has_sync_mgr = false;
    uint8_t sync_4f8 = 0;
    uint8_t sync_4f9 = 0;
    uint32_t sync_pending_508 = 0;
};

void seh_read_stage13_subgates(const ResolvedFlowSymbols& syms, Stage13SubGateDiag& out) noexcept {
    out = Stage13SubGateDiag{};
    __try {
        if (!syms.g_game_client || !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x60, sizeof(void*))) {
            return;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm || !is_ptr_readable(lm + syms.loading_sync_holder_offset, sizeof(void*))) {
            return;
        }
        const auto* holder = *reinterpret_cast<const uint8_t* const*>(lm + syms.loading_sync_holder_offset);
        if (!holder || !is_ptr_readable(holder, sizeof(void*))) {
            return;
        }
        const auto* scene_wrap = *reinterpret_cast<const uint8_t* const*>(holder);
        if (!scene_wrap || !is_ptr_readable(scene_wrap + 0x88, sizeof(void*))) {
            return;
        }
        const auto* sync_mgr = *reinterpret_cast<const uint8_t* const*>(scene_wrap + 0x88);
        if (!sync_mgr ||
            !is_ptr_readable(sync_mgr + 0x4F8, 2) ||
            !is_ptr_readable(sync_mgr + 0x508, sizeof(uint32_t))) {
            return;
        }
        out.sync_4f8 = sync_mgr[0x4F8];
        out.sync_4f9 = sync_mgr[0x4F9];
        out.sync_pending_508 = *reinterpret_cast<const uint32_t*>(sync_mgr + 0x508);
        out.has_sync_mgr = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

struct Stage22SubGateDiag {
    bool has_pso_pending = false;
    uint32_t pso_pending = 0;
    bool has_blocking_actors = false;
    uint32_t blocking_actors = 0;
    bool has_seq_handle = false;
    int32_t seq_handle = -1;
    bool has_pso_hold = false;
    float pso_hold_sec = -1.0f;
    bool has_act20 = false;
    uint32_t act20 = 0;
};

void seh_read_stage22_subgates(const ResolvedFlowSymbols& syms, Stage22SubGateDiag& out) noexcept {
    out = Stage22SubGateDiag{};
    __try {
        if (!syms.g_game_client || !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x60, sizeof(void*))) {
            return;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm) {
            return;
        }
        if (is_ptr_readable(lm + syms.loading_pso_mgr_offset, sizeof(void*))) {
            const auto* pso_mgr = *reinterpret_cast<const uint8_t* const*>(lm + syms.loading_pso_mgr_offset);
            if (pso_mgr && is_ptr_readable(pso_mgr + 0x488, sizeof(uint32_t))) {
                out.pso_pending = *reinterpret_cast<const uint32_t*>(pso_mgr + 0x488);
                out.has_pso_pending = true;
            }
        }
        if (is_ptr_readable(lm + syms.loading_blocking_actors_offset, sizeof(uint32_t))) {
            out.blocking_actors = *reinterpret_cast<const uint32_t*>(lm + syms.loading_blocking_actors_offset);
            out.has_blocking_actors = true;
        }
        if (is_ptr_readable(lm + 0x20, sizeof(uint32_t))) {
            out.act20 = (*reinterpret_cast<const uint32_t*>(lm + 0x20)) & 0x1FFFFFFFu;
            out.has_act20 = true;
        }
        if (syms.seq_wait_offsets_verified && is_ptr_readable(lm + syms.seq_id_offset, sizeof(int32_t))) {
            out.seq_handle = *reinterpret_cast<const int32_t*>(lm + syms.seq_id_offset);
            out.has_seq_handle = true;
        }
        if (syms.g_stage22_pso_hold_sec && is_ptr_readable(syms.g_stage22_pso_hold_sec, sizeof(float))) {
            out.pso_hold_sec = *syms.g_stage22_pso_hold_sec;
            out.has_pso_hold = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

enum class SeqSpeedBoostStatus : uint8_t {
    GateOrLookupFailed = 0,
    AlreadyAtTarget,
    Boosted,
};

SeqSpeedBoostStatus seh_boost_loading_sequence_speed(
    const ResolvedFlowSymbols& syms,
    int speed_scale,
    int32_t& out_handle,
    uint8_t& out_stage,
    float& out_orig_speed,
    float& out_applied_speed) noexcept {
    out_handle = -1;
    out_stage = 0;
    out_orig_speed = 1.0f;
    out_applied_speed = 1.0f;
    if (!syms.seq_speed_offsets_verified || !syms.seq_wait_offsets_verified || !syms.g_game_client || speed_scale <= 1) {
        return SeqSpeedBoostStatus::GateOrLookupFailed;
    }
    const float target = static_cast<float>(std::clamp(speed_scale, kMinLoadingSequenceSpeed, kMaxLoadingSequenceSpeed));
    __try {
        if (!is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return SeqSpeedBoostStatus::GateOrLookupFailed;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x60, sizeof(void*))) {
            return SeqSpeedBoostStatus::GateOrLookupFailed;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm ||
            !is_ptr_readable(lm + syms.loading_state_offset, 1) ||
            !is_ptr_readable(lm + syms.seq_id_offset, sizeof(int32_t)) ||
            !is_ptr_readable(lm + syms.seq_phase_offset, 1) ||
            !is_ptr_readable(lm + syms.seq_mgr_offset, sizeof(void*))) {
            return SeqSpeedBoostStatus::GateOrLookupFailed;
        }
        // Re-verify live loading stage, sequence handle, sequence phase, and (for Stage 22) PSO/actor gates right before writing.
        const uint8_t live_stage = lm[syms.loading_state_offset];
        const int32_t seq_handle = *reinterpret_cast<const int32_t*>(lm + syms.seq_id_offset);
        const uint8_t seq_phase = lm[syms.seq_phase_offset];
        bool pso_ready = false;
        bool actors_ready = false;
        if (live_stage == 22u) {
            if (!is_ptr_readable(lm + syms.loading_pso_mgr_offset, sizeof(void*)) ||
                !is_ptr_readable(lm + syms.loading_blocking_actors_offset, sizeof(uint32_t))) {
                return SeqSpeedBoostStatus::GateOrLookupFailed;
            }
            const auto* pso_mgr = *reinterpret_cast<const uint8_t* const*>(lm + syms.loading_pso_mgr_offset);
            if (!pso_mgr || !is_ptr_readable(pso_mgr + 0x488, sizeof(uint32_t))) {
                return SeqSpeedBoostStatus::GateOrLookupFailed;
            }
            const uint32_t pso_pending = *reinterpret_cast<const uint32_t*>(pso_mgr + 0x488);
            const uint32_t blocking_actors = *reinterpret_cast<const uint32_t*>(lm + syms.loading_blocking_actors_offset);
            pso_ready = (pso_pending == 0u);
            actors_ready = (blocking_actors == 0u);
        }
        if (!should_accelerate_loading_sequence(
                true, true, speed_scale, live_stage, syms.loading_terminal_state, seq_handle,
                seq_phase, pso_ready, actors_ready)) {
            return SeqSpeedBoostStatus::GateOrLookupFailed;
        }

        const auto* seq_mgr = *reinterpret_cast<const uint8_t* const*>(lm + syms.seq_mgr_offset);
        if (!seq_mgr ||
            !is_ptr_readable(seq_mgr + syms.seq_active_count_offset, sizeof(uint32_t)) ||
            !is_ptr_readable(seq_mgr + syms.seq_active_ptr_offset, sizeof(void*))) {
            return SeqSpeedBoostStatus::GateOrLookupFailed;
        }
        const uint32_t cnt = *reinterpret_cast<const uint32_t*>(seq_mgr + syms.seq_active_count_offset);
        if (cnt == 0u || cnt > 64u) {
            return SeqSpeedBoostStatus::GateOrLookupFailed;
        }
        auto* const* arr = *reinterpret_cast<uint8_t* const* const*>(seq_mgr + syms.seq_active_ptr_offset);
        if (!arr || !is_ptr_readable(arr, static_cast<size_t>(cnt) * sizeof(void*))) {
            return SeqSpeedBoostStatus::GateOrLookupFailed;
        }
        for (uint32_t i = 0; i < cnt; ++i) {
            uint8_t* seq = arr[i];
            if (!seq ||
                !is_ptr_readable(seq + syms.seq_is_active_offset, 1) ||
                !is_ptr_readable(seq + syms.seq_handle_offset, sizeof(int32_t)) ||
                !is_ptr_writable(seq + syms.seq_play_speed_offset, sizeof(float))) {
                continue;
            }
            if (seq[syms.seq_is_active_offset] == 0u) {
                continue;
            }
            if (*reinterpret_cast<const int32_t*>(seq + syms.seq_handle_offset) != seq_handle) {
                continue;
            }
            auto* speed_ptr = reinterpret_cast<float*>(seq + syms.seq_play_speed_offset);
            const float cur_speed = *speed_ptr;
            if (!std::isfinite(cur_speed) || cur_speed < 0.05f || cur_speed > 50.0f) {
                return SeqSpeedBoostStatus::GateOrLookupFailed;
            }
            out_handle = seq_handle;
            out_stage = live_stage;
            if (std::fabs(cur_speed - target) < 0.01f) {
                return SeqSpeedBoostStatus::AlreadyAtTarget;
            }
            *speed_ptr = target;
            out_orig_speed = cur_speed;
            out_applied_speed = target;
            return SeqSpeedBoostStatus::Boosted;
        }
        return SeqSpeedBoostStatus::GateOrLookupFailed;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return SeqSpeedBoostStatus::GateOrLookupFailed;
    }
}

void seh_restore_loading_sequence_speed(
    const ResolvedFlowSymbols& syms,
    int32_t target_handle,
    float orig_speed) noexcept {
    if (target_handle == -1 || !syms.seq_speed_offsets_verified || !syms.g_game_client ||
        !std::isfinite(orig_speed) || orig_speed < 0.05f || orig_speed > 50.0f) {
        return;
    }
    __try {
        if (!is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x60, sizeof(void*))) {
            return;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm || !is_ptr_readable(lm + syms.seq_mgr_offset, sizeof(void*))) {
            return;
        }
        const auto* seq_mgr = *reinterpret_cast<const uint8_t* const*>(lm + syms.seq_mgr_offset);
        if (!seq_mgr ||
            !is_ptr_readable(seq_mgr + syms.seq_active_count_offset, sizeof(uint32_t)) ||
            !is_ptr_readable(seq_mgr + syms.seq_active_ptr_offset, sizeof(void*))) {
            return;
        }
        const uint32_t cnt = *reinterpret_cast<const uint32_t*>(seq_mgr + syms.seq_active_count_offset);
        if (cnt == 0u || cnt > 64u) {
            return;
        }
        auto* const* arr = *reinterpret_cast<uint8_t* const* const*>(seq_mgr + syms.seq_active_ptr_offset);
        if (!arr || !is_ptr_readable(arr, static_cast<size_t>(cnt) * sizeof(void*))) {
            return;
        }
        for (uint32_t i = 0; i < cnt; ++i) {
            uint8_t* seq = arr[i];
            if (!seq ||
                !is_ptr_readable(seq + syms.seq_is_active_offset, 1) ||
                !is_ptr_readable(seq + syms.seq_handle_offset, sizeof(int32_t)) ||
                !is_ptr_writable(seq + syms.seq_play_speed_offset, sizeof(float))) {
                continue;
            }
            if (seq[syms.seq_is_active_offset] != 0u &&
                *reinterpret_cast<const int32_t*>(seq + syms.seq_handle_offset) == target_handle) {
                *reinterpret_cast<float*>(seq + syms.seq_play_speed_offset) = orig_speed;
                return;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

struct LoadingFlagsDiag {
    bool has_flags = false;
    uint32_t map_id = 0;
    uint8_t f251 = 0;
    uint8_t f252 = 0;
    uint8_t f253 = 0;
    uint8_t mode_cb = 0;
};

void seh_read_loading_flags(const ResolvedFlowSymbols& syms, LoadingFlagsDiag& out) noexcept {
    out = LoadingFlagsDiag{};
    __try {
        if (!syms.g_game_client || !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + 0x60, sizeof(void*))) {
            return;
        }
        const auto* lm = *reinterpret_cast<const uint8_t* const*>(gc + 0x60);
        if (!lm || !is_ptr_readable(lm + syms.loading_mode_offset, 1) ||
            !is_ptr_readable(lm + syms.loading_map_id_offset, sizeof(uint32_t)) ||
            !is_ptr_readable(lm + syms.loading_flags_offset, 3)) {
            return;
        }
        out.mode_cb = lm[syms.loading_mode_offset];
        out.map_id = *reinterpret_cast<const uint32_t*>(lm + syms.loading_map_id_offset);
        out.f251 = lm[syms.loading_flags_offset];
        out.f252 = lm[syms.loading_flags_offset + 1u];
        out.f253 = lm[syms.loading_flags_offset + 2u];
        out.has_flags = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void seh_restore_boosts(
    const ResolvedFlowSymbols& syms,
    SavedBoostSnapshot& saved) noexcept;

bool seh_apply_boosts(
    const ResolvedFlowSymbols& syms,
    const FlowConfig& cfg,
    SavedBoostSnapshot& saved) noexcept {
    if (saved.active) {
        return true;
    }
    saved = SavedBoostSnapshot{};
    saved.active = true; // Mark active before first write so any partial SEH fault rolls back cleanly.
    saved.applied_boost_streaming = cfg.boost_streaming_budgets;
    saved.applied_streaming_scale = cfg.streaming_budget_scale;
    saved.applied_actor_login = cfg.actor_login_per_frame;
    saved.applied_fast_pso_hold = cfg.fast_pso_hold;

    bool faulted = false;
    __try {
        if (cfg.actor_login_per_frame && syms.g_actor_login_per_frame &&
            is_ptr_writable(syms.g_actor_login_per_frame, 1)) {
            saved.orig_actor_login = *syms.g_actor_login_per_frame;
            saved.actor_login_saved = true;
            *syms.g_actor_login_per_frame = 1u;
        }

        if (cfg.fast_pso_hold && syms.g_stage22_pso_hold_sec &&
            is_ptr_writable(syms.g_stage22_pso_hold_sec, sizeof(float))) {
            const float cur_hold = *syms.g_stage22_pso_hold_sec;
            if (std::isfinite(cur_hold) && cur_hold > kFastPsoHoldTargetSec && cur_hold <= 30.0f) {
                saved.orig_pso_hold = cur_hold;
                saved.pso_hold_saved = true;
                *syms.g_stage22_pso_hold_sec = kFastPsoHoldTargetSec;
            }
        }

        if (cfg.boost_streaming_budgets) {
            if (syms.g_static_mesh_budget && is_ptr_writable(syms.g_static_mesh_budget, sizeof(int32_t))) {
                saved.orig_static_mesh_budget = *syms.g_static_mesh_budget;
                saved.static_mesh_saved = true;
                *syms.g_static_mesh_budget = compute_scaled_budget(saved.orig_static_mesh_budget, cfg.streaming_budget_scale);
            }
            if (syms.g_texture_budget && is_ptr_writable(syms.g_texture_budget, sizeof(int32_t))) {
                // Keep g_texture_budget_enable untouched so secondary texture upload batch caps (1024, 16, 16)
                // in the streaming task scheduler are never bypassed with 0xFFFFFFFF.
                saved.orig_texture_budget = *syms.g_texture_budget;
                saved.texture_saved = true;
                *syms.g_texture_budget = compute_scaled_budget(saved.orig_texture_budget, cfg.streaming_budget_scale);
            }
            if (syms.g_texture_batch_cap_a && is_ptr_writable(syms.g_texture_batch_cap_a, sizeof(int32_t))) {
                const int32_t cur_cap = *syms.g_texture_batch_cap_a;
                if (cur_cap > 0 && cur_cap <= 512) {
                    saved.orig_texture_batch_a = cur_cap;
                    saved.texture_batch_a_saved = true;
                    *syms.g_texture_batch_cap_a = compute_scaled_batch_cap(cur_cap, cfg.streaming_budget_scale, 512);
                }
            }
            if (syms.g_texture_batch_cap_b && is_ptr_writable(syms.g_texture_batch_cap_b, sizeof(int32_t))) {
                const int32_t cur_cap = *syms.g_texture_batch_cap_b;
                if (cur_cap > 0 && cur_cap <= 512) {
                    saved.orig_texture_batch_b = cur_cap;
                    saved.texture_batch_b_saved = true;
                    *syms.g_texture_batch_cap_b = compute_scaled_batch_cap(cur_cap, cfg.streaming_budget_scale, 512);
                }
            }
            if (syms.g_actor_budget_a && is_ptr_writable(syms.g_actor_budget_a, sizeof(int32_t))) {
                saved.orig_actor_budget_a = *syms.g_actor_budget_a;
                saved.actor_budget_a_saved = true;
                *syms.g_actor_budget_a = compute_scaled_budget(saved.orig_actor_budget_a, cfg.streaming_budget_scale);
            }
            if (syms.g_actor_budget_b && is_ptr_writable(syms.g_actor_budget_b, sizeof(int32_t))) {
                saved.orig_actor_budget_b = *syms.g_actor_budget_b;
                saved.actor_budget_b_saved = true;
                *syms.g_actor_budget_b = compute_scaled_budget(saved.orig_actor_budget_b, cfg.streaming_budget_scale);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }

    if (faulted) {
        seh_restore_boosts(syms, saved);
        return false;
    }
    return true;
}

void seh_restore_boosts(
    const ResolvedFlowSymbols& syms,
    SavedBoostSnapshot& saved) noexcept {
    if (!saved.active) {
        return;
    }
    __try {
        if (saved.actor_budget_b_saved && syms.g_actor_budget_b && is_ptr_writable(syms.g_actor_budget_b, sizeof(int32_t))) {
            *syms.g_actor_budget_b = saved.orig_actor_budget_b;
        }
        if (saved.actor_budget_a_saved && syms.g_actor_budget_a && is_ptr_writable(syms.g_actor_budget_a, sizeof(int32_t))) {
            *syms.g_actor_budget_a = saved.orig_actor_budget_a;
        }
        if (saved.texture_batch_b_saved && syms.g_texture_batch_cap_b && is_ptr_writable(syms.g_texture_batch_cap_b, sizeof(int32_t))) {
            *syms.g_texture_batch_cap_b = saved.orig_texture_batch_b;
        }
        if (saved.texture_batch_a_saved && syms.g_texture_batch_cap_a && is_ptr_writable(syms.g_texture_batch_cap_a, sizeof(int32_t))) {
            *syms.g_texture_batch_cap_a = saved.orig_texture_batch_a;
        }
        if (saved.texture_saved && syms.g_texture_budget && is_ptr_writable(syms.g_texture_budget, sizeof(int32_t))) {
            *syms.g_texture_budget = saved.orig_texture_budget;
        }
        if (saved.static_mesh_saved && syms.g_static_mesh_budget && is_ptr_writable(syms.g_static_mesh_budget, sizeof(int32_t))) {
            *syms.g_static_mesh_budget = saved.orig_static_mesh_budget;
        }
        if (saved.pso_hold_saved && syms.g_stage22_pso_hold_sec &&
            is_ptr_writable(syms.g_stage22_pso_hold_sec, sizeof(float))) {
            *syms.g_stage22_pso_hold_sec = saved.orig_pso_hold;
        }
        if (saved.actor_login_saved && syms.g_actor_login_per_frame && is_ptr_writable(syms.g_actor_login_per_frame, 1)) {
            *syms.g_actor_login_per_frame = saved.orig_actor_login;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    saved = SavedBoostSnapshot{};
}

struct ResourceLoaderProbeResult {
    bool found = false;
    uint32_t game_client_offset = 0;
    uint32_t worker_count = 0;
    std::array<uintptr_t, 8> worker_vtables{};
};

void seh_probe_resource_loader(const ResolvedFlowSymbols& syms, ResourceLoaderProbeResult& out) noexcept {
    out = ResourceLoaderProbeResult{};
    __try {
        if (!syms.g_game_client || syms.resource_loader_vftable == 0 ||
            !is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return;
        }
        const auto* game_client = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!game_client || !is_ptr_readable(game_client, 0x150)) {
            return;
        }
        for (uint32_t off = 0; off < 0x150; off += 8) {
            const auto* candidate = *reinterpret_cast<const uint8_t* const*>(game_client + off);
            if (!candidate || !is_ptr_readable(candidate, 0x24)) {
                continue;
            }
            const uintptr_t vt = *reinterpret_cast<const uintptr_t*>(candidate);
            if (vt == syms.resource_loader_vftable) {
                out.found = true;
                out.game_client_offset = off;
                const auto* workers = *reinterpret_cast<const uint8_t* const* const*>(candidate + 0x10);
                const uint32_t cnt = *reinterpret_cast<const uint32_t*>(candidate + 0x18);
                out.worker_count = cnt;
                if (workers && cnt > 0 && cnt <= 8u && is_ptr_readable(workers, cnt * sizeof(void*))) {
                    for (uint32_t i = 0; i < cnt; ++i) {
                        const auto* w = workers[i];
                        if (w && is_ptr_readable(w, sizeof(uintptr_t))) {
                            out.worker_vtables[i] = *reinterpret_cast<const uintptr_t*>(w);
                        }
                    }
                }
                return;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

struct GameWindowSearch {
    DWORD pid = 0;
    HWND best = nullptr;
    int best_area = 0;
};

BOOL CALLBACK enum_game_window_proc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<GameWindowSearch*>(lp);
    DWORD wpid = 0;
    GetWindowThreadProcessId(hwnd, &wpid);
    if (wpid != ctx->pid) {
        return TRUE;
    }
    if (!IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != nullptr) {
        return TRUE;
    }
    wchar_t cls[64]{};
    if (GetClassNameW(hwnd, cls, 64) > 0) {
        if (std::wcsstr(cls, L"Nax") != nullptr ||
            std::wcsstr(cls, L"Splash") != nullptr ||
            std::wcsstr(cls, L"splash") != nullptr) {
            return TRUE;
        }
    }
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) {
        return TRUE;
    }
    const int area = (rc.right - rc.left) * (rc.bottom - rc.top);
    if (area > ctx->best_area && (rc.right - rc.left) >= 320 && (rc.bottom - rc.top) >= 200) {
        ctx->best_area = area;
        ctx->best = hwnd;
    }
    return TRUE;
}

struct SplashSearch {
    DWORD pid = 0;
    int hidden_count = 0;
};

BOOL CALLBACK enum_splash_window_proc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<SplashSearch*>(lp);
    DWORD wpid = 0;
    GetWindowThreadProcessId(hwnd, &wpid);
    if (wpid != ctx->pid || !IsWindowVisible(hwnd)) {
        return TRUE;
    }
    wchar_t cls[96]{};
    wchar_t title[96]{};
    GetClassNameW(hwnd, cls, 96);
    GetWindowTextW(hwnd, title, 96);
    if (std::wcsstr(cls, L"Nax") != nullptr) {
        return TRUE;
    }
    const bool looks_splash =
        (std::wcsstr(cls, L"Splash") != nullptr) ||
        (std::wcsstr(cls, L"splash") != nullptr) ||
        (std::wcsstr(title, L"Splash") != nullptr) ||
        (std::wcsstr(title, L"Launcher") != nullptr);
    if (looks_splash) {
        ShowWindowAsync(hwnd, SW_HIDE);
        ++ctx->hidden_count;
    }
    return TRUE;
}

bool prewarm_single_file(
    const std::wstring& path,
    size_t max_bytes_for_file,
    std::vector<uint8_t>& scratch,
    const std::atomic<bool>& stop_flag,
    uint64_t& total_bytes,
    uint64_t cap_bytes,
    uint32_t& file_count) {
    if (stop_flag.load(std::memory_order_acquire) || total_bytes >= cap_bytes) {
        return false;
    }
    HANDLE h = CreateFileW(
        path.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN,
        nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    size_t read_for_file = 0;
    bool touched = false;
    while (!stop_flag.load(std::memory_order_acquire) && total_bytes < cap_bytes) {
        const size_t rem_file = (max_bytes_for_file > 0)
            ? (max_bytes_for_file - read_for_file)
            : scratch.size();
        if (max_bytes_for_file > 0 && rem_file == 0) {
            break;
        }
        const uint64_t rem_cap = cap_bytes - total_bytes;
        const size_t to_read = static_cast<size_t>(std::min<uint64_t>(
            std::min<size_t>(scratch.size(), rem_file), rem_cap));
        if (to_read == 0) {
            break;
        }
        DWORD got = 0;
        if (!ReadFile(h, scratch.data(), static_cast<DWORD>(to_read), &got, nullptr) || got == 0) {
            break;
        }
        read_for_file += got;
        total_bytes += got;
        touched = true;
    }
    CloseHandle(h);
    if (touched) {
        ++file_count;
    }
    return touched;
}

void prewarm_directory_matching(
    const std::wstring& dir,
    const std::wstring& pattern,
    size_t max_bytes_per_file,
    std::vector<uint8_t>& scratch,
    const std::atomic<bool>& stop_flag,
    uint64_t& total_bytes,
    uint64_t cap_bytes,
    uint32_t& file_count) {
    WIN32_FIND_DATAW fd{};
    const std::wstring query = dir + L"\\" + pattern;
    HANDLE h = FindFirstFileW(query.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (stop_flag.load(std::memory_order_acquire) || total_bytes >= cap_bytes) {
            break;
        }
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            continue;
        }
        prewarm_single_file(
            dir + L"\\" + fd.cFileName,
            max_bytes_per_file,
            scratch,
            stop_flag,
            total_bytes,
            cap_bytes,
            file_count);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

} // namespace

bool FlowBridge::initialize(const FlowConfig& initial_cfg, const std::wstring& game_root_dir) {
    game_root_dir_ = game_root_dir;
    logical_cpus_ = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if (logical_cpus_ == 0) {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        logical_cpus_ = si.dwNumberOfProcessors;
    }

    const bool ok = resolve_symbols();
    if (initial_cfg.enabled) {
        try_apply_task_workers_early(initial_cfg);
        hide_splash_windows_if_needed(initial_cfg);
    }

    if (initial_cfg.enabled && !game_root_dir_.empty() &&
        (initial_cfg.asset_prewarm || initial_cfg.loading_artwork_cover)) {
        prewarm_cap_mb_ = initial_cfg.asset_prewarm_cap_mb;
        prewarm_disk_assets_ = initial_cfg.asset_prewarm;
        stop_prewarm_.store(false, std::memory_order_release);
        prewarm_running_.store(true, std::memory_order_release);
        prewarm_thread_ = CreateThread(nullptr, 0, &FlowBridge::prewarm_thread_proc, this, 0, nullptr);
        if (!prewarm_thread_) {
            prewarm_running_.store(false, std::memory_order_release);
        }
    }

    return ok;
}

void FlowBridge::shutdown() {
    g_allow_pass1_terrain_skip.store(false, std::memory_order_release);
    stop_prewarm_.store(true, std::memory_order_release);
    if (prewarm_thread_) {
        WaitForSingleObject(prewarm_thread_, 1500);
        CloseHandle(prewarm_thread_);
        prewarm_thread_ = nullptr;
    }
    restore_all_boosts();
}

bool FlowBridge::resolve_symbols() {
    HMODULE exe = GetModuleHandleW(nullptr);
    if (!exe) {
        Logger::instance().error("GetModuleHandleW(nullptr) failed.");
        return false;
    }
    const uintptr_t base = reinterpret_cast<uintptr_t>(exe);

    SectionSpan code{};
    if (!find_loaded_pe_primary_code_section(base, code)) {
        Logger::instance().error("Failed to locate primary executable code section.");
        return false;
    }
    syms_.module_base = base;
    syms_.image_size = code.image_size;
    syms_.code_base = code.base_va;
    syms_.code_size = code.size;

    Logger::instance().info(
        "Scanning primary code section '%s': base=0x%llX rva=0x%X size=0x%zX imageSize=0x%X",
        code.name,
        static_cast<unsigned long long>(code.base_va),
        code.rva,
        code.size,
        code.image_size);

    uint32_t found = 0;

    auto resolve_writable_rip = [&](const char* label, const char* pat_str, size_t instr_off, size_t disp_off, size_t instr_len) -> uintptr_t {
        const AobPattern pat = parse_aob(pat_str);
        size_t off = 0;
        if (!find_aob_unique_readable(code.data, code.size, pat, off)) {
            Logger::instance().warn("AOB not uniquely matched: %s", label);
            return 0;
        }
        if (off + instr_off + instr_len > code.size) {
            Logger::instance().warn("Resolved %s instruction out of code bounds.", label);
            return 0;
        }
        const uintptr_t va = resolve_rip_relative(code.data + off + instr_off, code.base_va + off + instr_off, disp_off, instr_len);
        if (!is_ptr_in_module(va, base, code.image_size) || !is_ptr_writable(reinterpret_cast<const void*>(va), 1)) {
            Logger::instance().warn("Resolved %s outside writable module bounds: 0x%llX", label, static_cast<unsigned long long>(va));
            return 0;
        }
        ++found;
        return va;
    };

    // 1. g_game_client
    if (const uintptr_t va = resolve_writable_rip(
            "g_game_client",
            "48 8B 05 ?? ?? ?? ?? 48 8B 88 C8 00 00 00 48 8B 01 48 8D 4D 80 48 89 4C 24 70 C7 44 24 78 00 00 00 00",
            0, 3, 7)) {
        syms_.g_game_client = reinterpret_cast<void**>(va);
    }

    // 2. g_client_net (packet-ID-independent store in ClientNet teardown)
    if (const uintptr_t va = resolve_writable_rip(
            "g_client_net",
            "45 33 FF 4C 89 3D ?? ?? ?? ?? 48 8D 8B 20 01 00 00 E8 ?? ?? ?? ?? 90 48 8B 8B 18 01 00 00",
            3, 3, 7)) {
        syms_.g_client_net = reinterpret_cast<void**>(va);
    }

    // 3. WorkerThreadOverride (static global constructor initialization)
    if (const uintptr_t va = resolve_writable_rip(
            "WorkerThreadOverride",
            "41 B8 78 4B 5A E4 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 90 48 8D 05 ?? ?? ?? ?? 48 89 05 ?? ?? ?? ?? 48 89 3D ?? ?? ?? ??",
            33, 3, 7)) {
        syms_.g_task_worker_override = reinterpret_cast<int32_t*>(va);
    }

    // 4. UnthrottledActorLogin
    if (const uintptr_t va = resolve_writable_rip(
            "UnthrottledActorLogin",
            "80 3D ?? ?? ?? ?? 00 74 3A 48 8B 47 68 48 8B 48 20 44 0F B6 81 F0 02 00 00 41 80 F8 0F 0F 94 C1",
            0, 2, 7)) {
        syms_.g_actor_login_per_frame = reinterpret_cast<uint8_t*>(va);
    }

    // 6. StaticMeshBudgetEnable + StaticMeshBudget
    {
        const AobPattern pat = parse_aob("44 0F B6 3D ?? ?? ?? ?? 45 84 FF 4C 63 25 ?? ?? ?? ?? 75 0A 49 BC FF FF FF FF FF FF FF 7F");
        size_t off = 0;
        if (find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uintptr_t en_va = resolve_rip_relative(code.data + off, code.base_va + off, 4, 8);
            const uintptr_t val_va = resolve_rip_relative(code.data + off + 11, code.base_va + off + 11, 3, 7);
            if (is_ptr_in_module(en_va, base, code.image_size) && is_ptr_writable(reinterpret_cast<const void*>(en_va), 1) &&
                is_ptr_in_module(val_va, base, code.image_size) && is_ptr_writable(reinterpret_cast<const void*>(val_va), 4)) {
                syms_.g_static_mesh_budget_enable = reinterpret_cast<uint8_t*>(en_va);
                syms_.g_static_mesh_budget = reinterpret_cast<int32_t*>(val_va);
                ++found;
            }
        }
    }

    // 7. TextureBudgetEnable + TextureBudget
    {
        const AobPattern pat = parse_aob("80 3D ?? ?? ?? ?? 00 74 0D 48 63 3D ?? ?? ?? ?? 48 89 7D B0 EB 0E 48 B8 FF FF FF FF FF FF FF 7F");
        size_t off = 0;
        if (find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uintptr_t en_va = resolve_rip_relative(code.data + off, code.base_va + off, 2, 7);
            const uintptr_t val_va = resolve_rip_relative(code.data + off + 9, code.base_va + off + 9, 3, 7);
            if (is_ptr_in_module(en_va, base, code.image_size) && is_ptr_writable(reinterpret_cast<const void*>(en_va), 1) &&
                is_ptr_in_module(val_va, base, code.image_size) && is_ptr_writable(reinterpret_cast<const void*>(val_va), 4)) {
                syms_.g_texture_budget_enable = reinterpret_cast<uint8_t*>(en_va);
                syms_.g_texture_budget = reinterpret_cast<int32_t*>(val_va);
                ++found;
            }
        }
    }

    // 7b. Secondary per-frame texture streaming upload batch caps (16, 16), cross-verified against g_texture_budget_enable.
    {
        const AobPattern pat = parse_aob(
            "38 1D ?? ?? ?? ?? 74 2C "
            "44 8B 35 ?? ?? ?? ?? 45 85 F6 44 0F 48 F3 "
            "44 8B 25 ?? ?? ?? ?? 45 85 E4 44 0F 48 E3 "
            "8B 3D ?? ?? ?? ?? 85 FF 0F 48 FB 89 7D 50 EB 0D "
            "41 BE FF FF FF FF 45 8B E6 44 89 75 50");
        size_t off = 0;
        if (syms_.g_texture_budget_enable && find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uintptr_t en_va = resolve_rip_relative(code.data + off, code.base_va + off, 2, 6);
            const uintptr_t cap_a_va = resolve_rip_relative(code.data + off + 22, code.base_va + off + 22, 3, 7);
            const uintptr_t cap_b_va = resolve_rip_relative(code.data + off + 36, code.base_va + off + 36, 2, 6);
            if (en_va == reinterpret_cast<uintptr_t>(syms_.g_texture_budget_enable) &&
                is_ptr_in_module(cap_a_va, base, code.image_size) && is_ptr_writable(reinterpret_cast<const void*>(cap_a_va), 4) &&
                is_ptr_in_module(cap_b_va, base, code.image_size) && is_ptr_writable(reinterpret_cast<const void*>(cap_b_va), 4)) {
                syms_.g_texture_batch_cap_a = reinterpret_cast<int32_t*>(cap_a_va);
                syms_.g_texture_batch_cap_b = reinterpret_cast<int32_t*>(cap_b_va);
                ++found;
            }
        }
    }

    // 8. ActorBudgetA
    if (const uintptr_t va = resolve_writable_rip(
            "ActorBudgetA",
            "48 8B 03 B2 01 48 8B CB FF 50 20 4C 63 25 ?? ?? ?? ?? 4C 89 74 24 48 48 8D 4C 24 48 FF 15",
            11, 3, 7)) {
        syms_.g_actor_budget_a = reinterpret_cast<int32_t*>(va);
    }

    // 9. ActorBudgetB
    if (const uintptr_t va = resolve_writable_rip(
            "ActorBudgetB",
            "48 89 5D 80 48 89 5C 24 48 48 63 05 ?? ?? ?? ?? 48 89 45 90 48 89 5D 98 48 8D 4D 98 FF 15",
            9, 3, 7)) {
        syms_.g_actor_budget_b = reinterpret_cast<int32_t*>(va);
    }

    // 9. Loading state offset + terminal state comparison
    {
        const AobPattern pat = parse_aob(
            "48 8B 05 ?? ?? ?? ?? 48 8B 48 10 80 B9 ?? ?? ?? ?? ?? 73 04 B0 01 EB 42 48 8B 47 08");
        size_t off = 0;
        if (find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uint32_t st_off = *reinterpret_cast<const uint32_t*>(code.data + off + 13);
            const uint8_t term = code.data[off + 17];
            if (st_off >= 0x190 && st_off <= 0x1000 && term >= 2 && term <= 128) {
                syms_.loading_state_offset = st_off;
                syms_.loading_dest_pos_offset = st_off - 0x0Cu;
                syms_.loading_flags_offset = st_off + 0x05u;
                syms_.loading_mode_offset = st_off - 0x181u;
                syms_.loading_map_id_offset = st_off - 0x34u;
                syms_.loading_pso_mgr_offset = st_off - 0x3Cu;
                syms_.loading_blocking_actors_offset = st_off - 0x124u;
                syms_.loading_sync_holder_offset = st_off - 0x9Cu;
                syms_.loading_terminal_state = term;
                syms_.loading_layout_verified = true;
                ++found;
            }
        }
    }

    // 10. LoadingManager Stage 10 + Stage 21 sequence-wait offsets (cross-verified: +0x26C handle, +0x268 phase).
    {
        const AobPattern pat10 = parse_aob(
            "83 B9 ?? ?? ?? ?? FF 74 10 80 B9 ?? ?? ?? ?? 02 73 07 32 C0 E9 ?? ?? ?? ??");
        const AobPattern pat21 = parse_aob(
            "83 B9 ?? ?? ?? ?? FF 74 ?? 80 B9 ?? ?? ?? ?? 03 73 ?? 32 C0 48 83 C4");
        size_t off10 = 0;
        size_t off21 = 0;
        if (find_aob_unique_readable(code.data, code.size, pat10, off10) &&
            find_aob_unique_readable(code.data, code.size, pat21, off21)) {
            const uint32_t id10 = *reinterpret_cast<const uint32_t*>(code.data + off10 + 2);
            const uint32_t ph10 = *reinterpret_cast<const uint32_t*>(code.data + off10 + 11);
            const uint32_t id21 = *reinterpret_cast<const uint32_t*>(code.data + off21 + 2);
            const uint32_t ph21 = *reinterpret_cast<const uint32_t*>(code.data + off21 + 11);
            if (id10 == id21 && ph10 == ph21 &&
                id10 >= 0x40 && id10 <= 0x1000 &&
                ph10 >= 0x40 && ph10 <= 0x1000 &&
                (ph10 < id10 || ph10 >= id10 + sizeof(int32_t))) {
                syms_.seq_id_offset = id10;
                syms_.seq_phase_offset = ph10;
                syms_.seq_wait_offsets_verified = true;
                ++found;
            }
        }
    }

    // 16. Stage22_PsoHoldFloat (writable 2.0f minimum hold timer in Stage 22 PSO progress gate).
    if (const uintptr_t va = resolve_writable_rip(
            "Stage22_PsoHoldFloat",
            "C5 F3 5E F0 C5 FA 10 05 ?? ?? ?? ?? C5 4B 5C 07 C5 FA 5A C0 C5 FB 58 CA C5 EB 5E F9 FF 15 ?? ?? ?? ?? 80 BB ?? ?? ?? ?? 00",
            4, 4, 8)) {
        if (is_ptr_writable(reinterpret_cast<const void*>(va), sizeof(float))) {
            syms_.g_stage22_pso_hold_sec = reinterpret_cast<float*>(va);
        } else {
            --found;
        }
    }

    // 17. Stage 13 + Stage 16 terrain manager offset and isTerrainReady(bool) vtable offset (cross-verified: +0x188, +0x288).
    {
        const AobPattern pat13 = parse_aob(
            "C6 87 ?? ?? ?? ?? 0D E9 ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? 48 8B 01 33 D2 FF 90 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ??");
        const AobPattern pat16 = parse_aob(
            "48 8B 89 ?? ?? ?? ?? 48 8B 01 33 D2 FF 90 ?? ?? ?? ?? 84 C0 74 CA 80 BD ?? ?? ?? ?? 00 75 2B");
        size_t off13 = 0;
        size_t off16 = 0;
        if (find_aob_unique_readable(code.data, code.size, pat13, off13) &&
            find_aob_unique_readable(code.data, code.size, pat16, off16)) {
            const uint32_t st13 = *reinterpret_cast<const uint32_t*>(code.data + off13 + 2);
            const uint32_t tm13 = *reinterpret_cast<const uint32_t*>(code.data + off13 + 15);
            const uint32_t vo13 = *reinterpret_cast<const uint32_t*>(code.data + off13 + 26);
            const uint32_t tm16 = *reinterpret_cast<const uint32_t*>(code.data + off16 + 3);
            const uint32_t vo16 = *reinterpret_cast<const uint32_t*>(code.data + off16 + 14);
            const uint32_t fl16 = *reinterpret_cast<const uint32_t*>(code.data + off16 + 24);
            const bool state_ok = !syms_.loading_layout_verified ||
                (st13 == syms_.loading_state_offset && fl16 == syms_.loading_flags_offset);
            if (state_ok &&
                tm13 == tm16 && vo13 == vo16 &&
                tm13 >= 0x40 && tm13 <= 0x1000 && (tm13 % 8u) == 0u &&
                (vo13 % 8u) == 0u && (vo13 / 8u) >= 8u && (vo13 / 8u) < kMaxTerrainVtableSlots) {
                syms_.terrain_mgr_offset = tm13;
                syms_.terrain_ready_voff = vo13;
                syms_.terrain_vcall_verified = true;
                ++found;
            }
        }
    }

    // 18. Stage 22 SequenceManager lookup + active array + Sequencer::_playSpeed (cross-verified: +0x1F0, +0x60/+0x58, +0x1F1, +0x1F8, +0x1EC).
    {
        const AobPattern pat_lm = parse_aob(
            "8B 95 ?? ?? ?? ?? 48 8B 8D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 0F 85 ?? ?? ?? ?? 48 8D 54 24 38");
        const AobPattern pat_arr = parse_aob(
            "8B 51 ?? 33 FF 8B CF 85 D2 74 2A 4C 8B 46 ?? 8B C1 49 8B 04 C0 48 85 C0 74 15 40 38 B8 ?? ?? ?? ?? 74 0C 39 A8 ?? ?? ?? ??");
        const AobPattern pat_spd = parse_aob(
            "80 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? C5 F2 59 81 ?? ?? ?? ?? C5 FA 58 B1 ?? ?? ?? ??");
        size_t off_lm = 0;
        size_t off_arr = 0;
        size_t off_spd = 0;
        if (find_aob_unique_readable(code.data, code.size, pat_lm, off_lm) &&
            find_aob_unique_readable(code.data, code.size, pat_arr, off_arr) &&
            find_aob_unique_readable(code.data, code.size, pat_spd, off_spd)) {
            const uint32_t seq_id_lm = *reinterpret_cast<const uint32_t*>(code.data + off_lm + 2);
            const uint32_t seq_mgr_off = *reinterpret_cast<const uint32_t*>(code.data + off_lm + 9);
            const uint32_t cnt_off = code.data[off_arr + 2];
            const uint32_t ptr_off = code.data[off_arr + 14];
            const uint32_t act_off_a = *reinterpret_cast<const uint32_t*>(code.data + off_arr + 29);
            const uint32_t hdl_off = *reinterpret_cast<const uint32_t*>(code.data + off_arr + 37);
            const uint32_t act_off_b = *reinterpret_cast<const uint32_t*>(code.data + off_spd + 2);
            const uint32_t spd_off = *reinterpret_cast<const uint32_t*>(code.data + off_spd + 43);
            const bool id_ok = syms_.seq_wait_offsets_verified && (seq_id_lm == syms_.seq_id_offset);
            if (id_ok &&
                act_off_a == act_off_b &&
                seq_mgr_off >= 0x40 && seq_mgr_off <= 0x1000 && (seq_mgr_off % 8u) == 0u &&
                cnt_off >= 0x10 && ptr_off >= 0x10 && ptr_off != cnt_off && (ptr_off % 8u) == 0u &&
                act_off_a >= 0x40 && act_off_a <= 0x800 &&
                hdl_off >= 0x40 && hdl_off <= 0x800 && (hdl_off % 4u) == 0u &&
                spd_off >= 0x40 && spd_off <= 0x800 && (spd_off % 4u) == 0u && spd_off != hdl_off) {
                syms_.seq_mgr_offset = seq_mgr_off;
                syms_.seq_active_count_offset = cnt_off;
                syms_.seq_active_ptr_offset = ptr_off;
                syms_.seq_is_active_offset = act_off_a;
                syms_.seq_handle_offset = hdl_off;
                syms_.seq_play_speed_offset = spd_off;
                syms_.seq_speed_offsets_verified = true;
                ++found;
            }
        }
    }

    // Dialogue / Cutscene Fast-Forward AOBs (GameClient::getCinemaFastForwardSpeed @ 0xAB3276 and ffActive reader @ 0x6D408D).
    {
        const AobPattern pat_ff = parse_aob(
            "80 B9 ?? ?? ?? ?? 01 48 8B D9 75 17 E8 ?? ?? ?? ?? 84 C0 74 0E "
            "C5 FA 10 05 ?? ?? ?? ?? 48 83 C4 20 5B C3 "
            "48 8B 8B ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? "
            "BA ?? ?? ?? ?? 48 8B 48 ?? 48 85 C9 48 8D 41 ?? 48 0F 44 C2 "
            "BA ?? ?? ?? ?? 48 8B 08 48 85 C9 48 8D 81 ?? ?? ?? ?? 48 0F 44 C2 C5 FA 10 00");
        const AobPattern pat_act = parse_aob(
            "48 8B 05 ?? ?? ?? ?? 48 8B 48 ?? 44 38 A1 ?? ?? ?? ?? 74 71 C5 F8 2F F0 72 6B");
        size_t off_ff = 0;
        size_t off_act = 0;
        if (syms_.g_game_client &&
            find_aob_unique_readable(code.data, code.size, pat_ff, off_ff) &&
            find_aob_unique_readable(code.data, code.size, pat_act, off_act) &&
            off_ff + 0x61 <= code.size && off_act + 0x19 <= code.size) {
            const uintptr_t ff_ov_va = resolve_rip_relative(code.data + off_ff + 21, code.base_va + off_ff + 21, 4, 8);
            const uint32_t opt_mgr_off = *reinterpret_cast<const uint32_t*>(code.data + off_ff + 38);
            const uint32_t opt_voff = *reinterpret_cast<const uint32_t*>(code.data + off_ff + 47);
            const uint32_t opt_wrap_off = code.data[off_ff + 59];
            const uint32_t game_opt_off = code.data[off_ff + 66];
            const uint32_t ff_spd_off = *reinterpret_cast<const uint32_t*>(code.data + off_ff + 85);

            const uintptr_t gc_va = resolve_rip_relative(code.data + off_act, code.base_va + off_act, 3, 7);
            const uint32_t ci_off = code.data[off_act + 10];
            const uint32_t ff_act_off = *reinterpret_cast<const uint32_t*>(code.data + off_act + 14);

            if (gc_va == reinterpret_cast<uintptr_t>(syms_.g_game_client) &&
                ci_off >= 0x08 && ci_off <= 0x80u && (ci_off % 8u) == 0u &&
                ff_act_off >= 0x100 && ff_act_off <= 0x4000u &&
                opt_mgr_off >= 0x100 && opt_mgr_off <= 0x4000u && (opt_mgr_off % 8u) == 0u &&
                opt_voff >= 0x08 && opt_voff <= 0x400u && (opt_voff % 8u) == 0u &&
                opt_wrap_off >= 0x08 && opt_wrap_off <= 0x100u && (opt_wrap_off % 8u) == 0u &&
                game_opt_off >= 0x08 && game_opt_off <= 0x100u && (game_opt_off % 8u) == 0u &&
                ff_spd_off >= 0x40 && ff_spd_off <= 0x2000u && (ff_spd_off % 4u) == 0u &&
                is_ptr_in_module(ff_ov_va, base, code.image_size) &&
                is_ptr_writable(reinterpret_cast<const void*>(ff_ov_va), sizeof(float))) {
                syms_.client_inst_offset = ci_off;
                syms_.cinema_ff_active_offset = ff_act_off;
                syms_.opt_mgr_offset = opt_mgr_off;
                syms_.opt_holder_voff = opt_voff;
                syms_.opt_wrap_offset = opt_wrap_off;
                syms_.game_opt_offset = game_opt_off;
                syms_.cinema_ff_speed_offset = ff_spd_off;
                syms_.g_cinema_ff_override_speed = reinterpret_cast<float*>(ff_ov_va);
                syms_.dialogue_ff_verified = true;
            }
        }
    }

    // Optional diagnostic / metadata symbols (do not fail init if missing).
    {
        const AobPattern pat = parse_aob(
            "48 8D 05 ?? ?? ?? ?? 48 89 03 EB 03 49 8B ?? 48 8B 4F 38 48 3B D9 74 16");
        size_t off = 0;
        if (find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uintptr_t vt = resolve_rip_relative(code.data + off, code.base_va + off, 3, 7);
            if (is_ptr_in_module(vt, base, code.image_size)) {
                syms_.resource_loader_vftable = vt;
            }
        }
    }
    // Optional per-area artwork metadata symbols (g_l10n_mgr, g_knowledge_info_mgr, g_node_info_mgr).
    {
        const AobPattern pat = parse_aob(
            "8B 41 18 48 8B 0D ?? ?? ?? ?? 3B 41 60 72 08 48 8D 05 ?? ?? ?? ?? C3");
        size_t off = 0;
        if (find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uintptr_t va = resolve_rip_relative(code.data + off + 3, code.base_va + off + 3, 3, 7);
            if (is_ptr_in_module(va, base, code.image_size)) {
                syms_.g_l10n_mgr = reinterpret_cast<void**>(va);
            }
        }
    }
    {
        const AobPattern pat = parse_aob(
            "0F B7 97 88 01 00 00 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 4C 8B 0D ?? ?? ?? ?? 48 85 C0 4C 0F 45 C8");
        size_t off = 0;
        if (find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uintptr_t va = resolve_rip_relative(code.data + off + 7, code.base_va + off + 7, 3, 7);
            if (is_ptr_in_module(va, base, code.image_size)) {
                syms_.g_knowledge_info_mgr = reinterpret_cast<void**>(va);
            }
        }
    }
    {
        const AobPattern pat = parse_aob(
            "C8 8B 01 89 45 B7 8B D3 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 85 C0 48 0F 45 C8 8B 01");
        size_t off = 0;
        if (find_aob_unique_readable(code.data, code.size, pat, off)) {
            const uintptr_t va = resolve_rip_relative(code.data + off + 8, code.base_va + off + 8, 3, 7);
            if (is_ptr_in_module(va, base, code.image_size)) {
                syms_.g_node_info_mgr = reinterpret_cast<void**>(va);
            }
        }
    }
    syms_.resolved_core_count = found;

    Logger::instance().info(
        "Resolved %u/%u core symbols (loadOff=0x%X term=%u seqIdOff=0x%X seqPhOff=0x%X seqSpdOff=0x%X terrainOff=0x%X voff=0x%X psoHold=%s).",
        syms_.resolved_core_count,
        syms_.total_core_count,
        syms_.loading_state_offset,
        static_cast<unsigned>(syms_.loading_terminal_state),
        syms_.seq_wait_offsets_verified ? syms_.seq_id_offset : 0u,
        syms_.seq_wait_offsets_verified ? syms_.seq_phase_offset : 0u,
        syms_.seq_speed_offsets_verified ? syms_.seq_play_speed_offset : 0u,
        syms_.terrain_vcall_verified ? syms_.terrain_mgr_offset : 0u,
        syms_.terrain_vcall_verified ? syms_.terrain_ready_voff : 0u,
        syms_.g_stage22_pso_hold_sec ? "OK" : "MISSING");
    Logger::instance().flush();
    return syms_.can_read_loading_state();
}

bool seh_try_write_task_workers(int32_t* ptr, int desired, int32_t& out_actual, bool& out_written) noexcept {
    out_actual = 0;
    out_written = false;
    __try {
        const int32_t current = *ptr;
        if (current == 0) {
            *ptr = desired;
            out_actual = desired;
            out_written = true;
        } else {
            out_actual = current;
            out_written = false;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void FlowBridge::try_apply_task_workers_early(const FlowConfig& cfg) {
    if (!syms_.g_task_worker_override || !is_ptr_writable(syms_.g_task_worker_override, sizeof(int32_t))) {
        return;
    }
    const int desired = resolve_effective_task_workers(cfg.task_workers, logical_cpus_);
    if (desired <= 0) {
        Logger::instance().info("WorkerThreadLimit left at engine default (cfg=%s, logicalCPUs=%u).",
            format_task_workers(cfg.task_workers).c_str(), logical_cpus_);
        return;
    }

    int32_t actual = 0;
    bool written = false;
    if (seh_try_write_task_workers(syms_.g_task_worker_override, desired, actual, written)) {
        applied_task_workers_ = actual;
        task_workers_written_ = written;
        if (written) {
            Logger::instance().info("Applied zero-patch worker thread limit=%d (logicalCPUs=%u).",
                desired, logical_cpus_);
        } else {
            Logger::instance().info("Worker thread limit was already %d; left untouched.", actual);
        }
    } else {
        Logger::instance().warn("SEH fault while accessing worker thread limit.");
    }
}

void FlowBridge::apply_loading_boosts(const FlowConfig& cfg) {
    bool applied = false;
    bool has_actor_login = false;
    bool has_pso_hold = false;
    {
        std::lock_guard<std::mutex> lk(boost_mu_);
        applied = seh_apply_boosts(syms_, cfg, saved_);
        has_actor_login = saved_.actor_login_saved;
        has_pso_hold = saved_.pso_hold_saved;
    }
    if (applied && cfg.debug_logging) {
        Logger::instance().info(
            "Loading boosts applied (streamingScale=%dx, actorLogin=%d, fastPsoHold=%d).",
            cfg.boost_streaming_budgets ? cfg.streaming_budget_scale : 1,
            has_actor_login ? 1 : 0,
            has_pso_hold ? 1 : 0);
    }
}

void FlowBridge::restore_all_boosts() {
    g_allow_pass1_terrain_skip.store(false, std::memory_order_release);
    std::lock_guard<std::mutex> lk(boost_mu_);
    if (boosted_seq_handle_ != -1) {
        seh_restore_loading_sequence_speed(syms_, boosted_seq_handle_, boosted_seq_orig_speed_);
        boosted_seq_handle_ = -1;
        boosted_seq_orig_speed_ = 1.0f;
    }
    restore_dialogue_fast_forward_locked();
    if (saved_.active) {
        seh_restore_boosts(syms_, saved_);
    }
}

void FlowBridge::reconcile_active_boosts(const FlowConfig& cfg) {
    std::lock_guard<std::mutex> lk(boost_mu_);
    if (!saved_.active) {
        return;
    }
    const bool config_changed =
        (saved_.applied_boost_streaming != cfg.boost_streaming_budgets) ||
        (saved_.applied_streaming_scale != cfg.streaming_budget_scale) ||
        (saved_.applied_actor_login != cfg.actor_login_per_frame) ||
        (saved_.applied_fast_pso_hold != cfg.fast_pso_hold);
    if (config_changed) {
        seh_restore_boosts(syms_, saved_);
        seh_apply_boosts(syms_, cfg, saved_);
    }
}

void FlowBridge::ensure_terrain_vtable_hooked(const FlowConfig& cfg) {
    if (!cfg.enabled || !cfg.skip_pass1_terrain_wait || !syms_.terrain_vcall_verified || !syms_.can_read_loading_state()) {
        return;
    }
    TerrainMgrProbe probe{};
    if (!seh_probe_terrain_mgr(syms_, hooked_terrain_obj_, hooked_terrain_vt_, probe)) {
        terrain_vtable_hooked_.store(false, std::memory_order_release);
        return;
    }
    if (probe.already_hooked) {
        hooked_terrain_obj_ = probe.obj;
        hooked_terrain_vt_ = probe.orig_vt;
        terrain_vtable_hooked_.store(true, std::memory_order_release);
        return;
    }

    uintptr_t expected_orig = 0;
    const bool published_orig = g_orig_terrain_ready_fn.compare_exchange_strong(
        expected_orig, probe.orig_fn, std::memory_order_acq_rel, std::memory_order_acquire);
    if (!published_orig && expected_orig != probe.orig_fn) {
        terrain_vtable_hooked_.store(false, std::memory_order_release);
        if (!terrain_conflict_warned_) {
            terrain_conflict_warned_ = true;
            Logger::instance().warn(
                "Terrain manager vtable hook skipped: conflicting isTerrainReady target 0x%llX vs 0x%llX.",
                static_cast<unsigned long long>(probe.orig_fn - syms_.module_base),
                static_cast<unsigned long long>(expected_orig - syms_.module_base));
        }
        return;
    }

    const size_t slot = syms_.terrain_ready_voff / sizeof(uintptr_t);
    auto* storage = new (std::nothrow) uintptr_t[probe.slot_count + 2];
    if (!storage) {
        if (published_orig && hooked_terrain_obj_ == nullptr) {
            g_orig_terrain_ready_fn.store(0, std::memory_order_release);
        }
        return;
    }

    g_hook_game_client_ptr.store(syms_.g_game_client, std::memory_order_release);
    g_hook_loading_state_off.store(syms_.loading_state_offset, std::memory_order_release);

    if (!seh_install_cloned_terrain_vtable(probe, slot, storage)) {
        delete[] storage;
        if (published_orig && hooked_terrain_obj_ == nullptr) {
            g_orig_terrain_ready_fn.store(0, std::memory_order_release);
        }
        terrain_vtable_hooked_.store(false, std::memory_order_release);
        return;
    }

    uintptr_t* cloned_vt = storage + 1;
    {
        std::lock_guard<std::mutex> lk(g_cloned_vt_mu);
        g_cloned_vt_allocs.push_back(storage);
    }
    hooked_terrain_obj_ = probe.obj;
    hooked_terrain_vt_ = cloned_vt;
    terrain_vtable_hooked_.store(true, std::memory_order_release);

    Logger::instance().info(
        "Installed zero-patch cloned vtable hook on terrain manager (slot=%zu, slots=%zu, origRva=0x%llX).",
        slot,
        probe.slot_count,
        static_cast<unsigned long long>(probe.orig_fn - syms_.module_base));
    Logger::instance().flush();
}

void FlowBridge::hide_splash_windows_if_needed(const FlowConfig& cfg) {
    if (!cfg.hide_launcher_splash || splash_hidden_) {
        return;
    }
    SplashSearch ctx{};
    ctx.pid = GetCurrentProcessId();
    EnumWindows(&enum_splash_window_proc, reinterpret_cast<LPARAM>(&ctx));
    if (ctx.hidden_count > 0) {
        splash_hidden_ = true;
        Logger::instance().info("Hid %d launcher splash window(s) via Win32.", ctx.hidden_count);
    }
}

bool seh_read_float_safe(const float* ptr, float& out_val) noexcept {
    out_val = 0.0f;
    if (!ptr) {
        return false;
    }
    __try {
        if (!is_ptr_readable(ptr, sizeof(float))) {
            return false;
        }
        const float v = *ptr;
        if (!std::isfinite(v)) {
            return false;
        }
        out_val = v;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool seh_write_float_safe(float* ptr, float val) noexcept {
    if (!ptr || !std::isfinite(val)) {
        return false;
    }
    __try {
        if (!is_ptr_writable(ptr, sizeof(float))) {
            return false;
        }
        *ptr = val;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Pure lock-free pointer-chain resolver for GameOption::_cutSceneFastForwardSpeed (+0x6D0)
// and live cinema fast-forward hold flag ([g_game_client+0x20]+0x10B4). Never invokes engine vcalls.
bool seh_resolve_dialogue_ff_targets(
    const ResolvedFlowSymbols& syms,
    bool& out_ff_active,
    float*& out_speed_ptr) noexcept {
    out_ff_active = false;
    out_speed_ptr = nullptr;
    if (!syms.dialogue_ff_verified || !syms.g_game_client) {
        return false;
    }
    __try {
        if (!is_ptr_readable(syms.g_game_client, sizeof(void*))) {
            return false;
        }
        const auto* gc = reinterpret_cast<const uint8_t*>(*syms.g_game_client);
        if (!gc || !is_ptr_readable(gc + syms.client_inst_offset, sizeof(void*))) {
            return false;
        }
        const auto* ci = *reinterpret_cast<const uint8_t* const*>(gc + syms.client_inst_offset);
        if (!ci ||
            !is_ptr_readable(ci + syms.cinema_ff_active_offset, 1) ||
            !is_ptr_readable(ci + syms.opt_mgr_offset, sizeof(void*))) {
            return false;
        }
        out_ff_active = (ci[syms.cinema_ff_active_offset] != 0u);

        const auto* opt_mgr = *reinterpret_cast<const uint8_t* const*>(ci + syms.opt_mgr_offset);
        if (!opt_mgr || !is_ptr_readable(opt_mgr, sizeof(void*))) {
            return false;
        }
        const auto* vt = *reinterpret_cast<const uint8_t* const*>(opt_mgr);
        if (!vt || !is_ptr_readable(vt + syms.opt_holder_voff, sizeof(void*))) {
            return false;
        }
        const auto* getter = *reinterpret_cast<const uint8_t* const*>(vt + syms.opt_holder_voff);
        const uintptr_t getter_va = reinterpret_cast<uintptr_t>(getter);
        if (!getter ||
            !is_ptr_in_module(getter_va, syms.module_base, syms.image_size) ||
            !is_ptr_readable(getter, 8)) {
            return false;
        }
        // Inspect the pure getter stub: `mov rax, [rcx+disp8]; ret` (48 8B 41 xx C3) or `mov rax, [rcx+disp32]; ret` (48 8B 81 xxxxxxxx C3).
        // Require positive signed displacements so negative offsets cannot pass via unsigned extension.
        int32_t signed_holder_off = 0;
        if (getter[0] == 0x48 && getter[1] == 0x8B && getter[2] == 0x41 && getter[4] == 0xC3) {
            signed_holder_off = static_cast<int32_t>(static_cast<int8_t>(getter[3]));
        } else if (getter[0] == 0x48 && getter[1] == 0x8B && getter[2] == 0x81 && getter[7] == 0xC3) {
            signed_holder_off = *reinterpret_cast<const int32_t*>(getter + 3);
        } else {
            return false;
        }
        if (signed_holder_off <= 0 || signed_holder_off > 0x400 || (signed_holder_off % 8) != 0) {
            return false;
        }
        const uint32_t holder_off = static_cast<uint32_t>(signed_holder_off);
        if (!is_ptr_readable(opt_mgr + holder_off, sizeof(void*))) {
            return false;
        }
        const auto* opt_holder = *reinterpret_cast<const uint8_t* const*>(opt_mgr + holder_off);
        if (!opt_holder || !is_ptr_readable(opt_holder + syms.opt_wrap_offset, sizeof(void*))) {
            return false;
        }
        const auto* opt_wrap = *reinterpret_cast<const uint8_t* const*>(opt_holder + syms.opt_wrap_offset);
        if (!opt_wrap || !is_ptr_readable(opt_wrap + syms.game_opt_offset, sizeof(void*))) {
            return false;
        }
        auto* game_opt = *reinterpret_cast<uint8_t* const*>(opt_wrap + syms.game_opt_offset);
        if (!game_opt || !is_ptr_writable(game_opt + syms.cinema_ff_speed_offset, sizeof(float))) {
            return false;
        }
        out_speed_ptr = reinterpret_cast<float*>(game_opt + syms.cinema_ff_speed_offset);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out_ff_active = false;
        out_speed_ptr = nullptr;
        return false;
    }
}

void FlowBridge::restore_dialogue_fast_forward_locked() noexcept {
    if (!dialogue_ff_applied_) {
        return;
    }
    // Re-resolve the live GameOption pointer and verify it still holds our applied float before writing,
    // so a reallocated or torn-down GameOption object on reload/shutdown can never suffer a stale write.
    bool unused_active = false;
    float* live_speed_ptr = nullptr;
    if (dialogue_ff_speed_ptr_ &&
        std::isfinite(dialogue_ff_orig_speed_) &&
        dialogue_ff_orig_speed_ >= 0.5f &&
        dialogue_ff_orig_speed_ <= 50.0f &&
        seh_resolve_dialogue_ff_targets(syms_, unused_active, live_speed_ptr) &&
        live_speed_ptr == dialogue_ff_speed_ptr_) {
        float cur = 0.0f;
        if (seh_read_float_safe(live_speed_ptr, cur) &&
            std::fabs(cur - dialogue_ff_applied_speed_) < 0.05f) {
            seh_write_float_safe(live_speed_ptr, dialogue_ff_orig_speed_);
        }
    }
    if (dialogue_ff_override_saved_ &&
        syms_.g_cinema_ff_override_speed &&
        std::isfinite(dialogue_ff_orig_override_) &&
        dialogue_ff_orig_override_ >= 0.5f &&
        dialogue_ff_orig_override_ <= 50.0f) {
        seh_write_float_safe(syms_.g_cinema_ff_override_speed, dialogue_ff_orig_override_);
    }
    dialogue_ff_applied_ = false;
    dialogue_ff_speed_ptr_ = nullptr;
    dialogue_ff_applied_speed_ = 0.0f;
    dialogue_ff_override_saved_ = false;
}

void FlowBridge::sync_dialogue_fast_forward(const FlowConfig& cfg, bool world_entered, uint8_t ui_phase) {
    if (!syms_.dialogue_ff_verified) {
        return;
    }

    bool ff_active = false;
    float* speed_ptr = nullptr;
    const bool resolved = seh_resolve_dialogue_ff_targets(syms_, ff_active, speed_ptr);

    if (resolved && !dialogue_ff_init_logged_) {
        float vanilla_spd = 0.0f;
        float ov_spd = 0.0f;
        if (seh_read_float_safe(speed_ptr, vanilla_spd)) {
            seh_read_float_safe(syms_.g_cinema_ff_override_speed, ov_spd);
            dialogue_ff_init_logged_ = true;
            {
                std::lock_guard<std::mutex> lk(boost_mu_);
                if (!dialogue_ff_applied_ && vanilla_spd >= 0.5f && vanilla_spd <= 50.0f) {
                    dialogue_ff_orig_speed_ = vanilla_spd;
                }
            }
            Logger::instance().info(
                "DialogueFF ready: vanillaSpeed=%.2fx overrideSpeed=%.2fx (target=%dx, enabled=%d).",
                static_cast<double>(vanilla_spd),
                static_cast<double>(ov_spd),
                cfg.dialogue_fast_forward_speed,
                (cfg.enabled && cfg.fast_dialogue_forward) ? 1 : 0);
            Logger::instance().flush();
        }
    }

    const bool want_apply = resolved && should_apply_dialogue_fast_forward(
        cfg.enabled,
        cfg.fast_dialogue_forward,
        cfg.dialogue_fast_forward_speed,
        world_entered,
        load_sm_.is_loading(),
        ui_phase,
        ff_active);

    bool log_first_apply = false;
    float log_orig = 0.0f;
    float log_target = 0.0f;
    {
        std::lock_guard<std::mutex> lk(boost_mu_);
        if (!want_apply) {
            restore_dialogue_fast_forward_locked();
            return;
        }
        const float target = static_cast<float>(std::clamp(
            cfg.dialogue_fast_forward_speed,
            kMinDialogueFastForwardSpeed,
            kMaxDialogueFastForwardSpeed));

        // If GameOption was reallocated (e.g. reload), restore previous pointer and re-capture vanilla speed.
        if (dialogue_ff_applied_ && dialogue_ff_speed_ptr_ != speed_ptr) {
            restore_dialogue_fast_forward_locked();
        }

        if (!dialogue_ff_applied_) {
            float cur = 0.0f;
            if (!seh_read_float_safe(speed_ptr, cur) || cur < 0.5f || cur > 50.0f) {
                return;
            }
            if (!seh_write_float_safe(speed_ptr, target)) {
                return;
            }
            dialogue_ff_speed_ptr_ = speed_ptr;
            dialogue_ff_orig_speed_ = cur;
            dialogue_ff_applied_speed_ = target;
            dialogue_ff_applied_ = true;

            float ov_cur = 0.0f;
            if (syms_.g_cinema_ff_override_speed &&
                seh_read_float_safe(syms_.g_cinema_ff_override_speed, ov_cur) &&
                ov_cur >= 0.5f && ov_cur <= 50.0f &&
                target > ov_cur) {
                if (seh_write_float_safe(syms_.g_cinema_ff_override_speed, target)) {
                    dialogue_ff_orig_override_ = ov_cur;
                    dialogue_ff_override_saved_ = true;
                }
            }
            if (!dialogue_ff_first_apply_logged_) {
                dialogue_ff_first_apply_logged_ = true;
                log_first_apply = true;
                log_orig = cur;
                log_target = target;
            }
        } else if (std::fabs(dialogue_ff_applied_speed_ - target) > 0.01f) {
            if (seh_write_float_safe(speed_ptr, target)) {
                dialogue_ff_applied_speed_ = target;
            }
            if (syms_.g_cinema_ff_override_speed) {
                if (dialogue_ff_override_saved_) {
                    const float next_ov = (target > dialogue_ff_orig_override_) ? target : dialogue_ff_orig_override_;
                    seh_write_float_safe(syms_.g_cinema_ff_override_speed, next_ov);
                } else {
                    float ov_cur = 0.0f;
                    if (seh_read_float_safe(syms_.g_cinema_ff_override_speed, ov_cur) &&
                        ov_cur >= 0.5f && ov_cur <= 50.0f &&
                        target > ov_cur) {
                        if (seh_write_float_safe(syms_.g_cinema_ff_override_speed, target)) {
                            dialogue_ff_orig_override_ = ov_cur;
                            dialogue_ff_override_saved_ = true;
                        }
                    }
                }
            }
        }
    }
    if (log_first_apply) {
        Logger::instance().info(
            "DialogueFF applied during dialogue/cutscene (uiPhase=0x%02X, hold=%d): %.2fx -> %.1fx.",
            static_cast<unsigned>(ui_phase),
            ff_active ? 1 : 0,
            static_cast<double>(log_orig),
            static_cast<double>(log_target));
        Logger::instance().flush();
    }
}

void FlowBridge::probe_resource_loader_once(const FlowConfig& cfg) {
    if (!cfg.probe_resource_loader || resource_loader_probed_ || !syms_.g_game_client) {
        return;
    }
    if (!is_ptr_readable(syms_.g_game_client, sizeof(void*)) || *syms_.g_game_client == nullptr) {
        return;
    }
    resource_loader_probed_ = true;
    ResourceLoaderProbeResult res{};
    seh_probe_resource_loader(syms_, res);
    resource_loader_found_ = res.found;
    resource_loader_offset_ = res.game_client_offset;
    resource_loader_workers_ = res.worker_count;
    if (res.found) {
        Logger::instance().info(
            "ResourceLoader probe: FOUND at g_game_client+0x%X (workers=%u, vt0=0x%llX, vt1=0x%llX).",
            res.game_client_offset,
            res.worker_count,
            static_cast<unsigned long long>(res.worker_vtables[0] ? (res.worker_vtables[0] - syms_.module_base) : 0),
            static_cast<unsigned long long>(res.worker_vtables[1] ? (res.worker_vtables[1] - syms_.module_base) : 0));
    } else {
        Logger::instance().info(
            "ResourceLoader probe: not directly inside g_game_client+0x00..0x150 (vftable RVA=0x%llX).",
            static_cast<unsigned long long>(syms_.resource_loader_vftable ? (syms_.resource_loader_vftable - syms_.module_base) : 0));
    }
    Logger::instance().flush();
}

bool FlowBridge::read_engine_state(
    uint8_t& out_loading_state,
    bool& out_world_entered,
    uint8_t& out_ui_phase) const noexcept {
    return seh_read_loading_and_world(syms_, out_loading_state, out_world_entered, out_ui_phase);
}

HWND FlowBridge::find_game_window() const noexcept {
    GameWindowSearch ctx{};
    ctx.pid = GetCurrentProcessId();
    EnumWindows(&enum_game_window_proc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.best;
}

void FlowBridge::sync_mfplat_startup_skip(const FlowConfig& cfg, bool disarm_permanently) {
    if (disarm_permanently) {
        mfplat_disarmed_for_session_ = true;
    }
    HMODULE mf = GetModuleHandleW(L"mfplat.dll");
    if (!mf) {
        return;
    }
    using SetSkipFn = void(__cdecl*)(int);
    using GetStatsFn = void(__cdecl*)(uint32_t*, uint64_t*, uint32_t*, uint32_t);
    auto set_fn = reinterpret_cast<SetSkipFn>(GetProcAddress(mf, "NaxMfPlat_SetStartupSkip"));
    auto get_fn = reinterpret_cast<GetStatsFn>(GetProcAddress(mf, "NaxMfPlat_GetSkipStats"));
    if (set_fn) {
        const bool allow = !mfplat_disarmed_for_session_ && cfg.enabled && cfg.skip_startup_cinematics;
        set_fn(allow ? 1 : 0);
    }
    if (get_fn) {
        uint32_t cnt = 0;
        uint64_t saved = 0;
        uint32_t sizes[8]{};
        get_fn(&cnt, &saved, sizes, 8);
        if (cnt > last_logged_skipped_videos_) {
            std::string size_list;
            const uint32_t n = std::min<uint32_t>(cnt, 8u);
            for (uint32_t i = last_logged_skipped_videos_; i < n; ++i) {
                if (!size_list.empty()) {
                    size_list += ", ";
                }
                size_list += std::to_string(sizes[i]);
                size_list += " B";
            }
            last_logged_skipped_videos_ = cnt;
            Logger::instance().info(
                "Startup cinematics skipped via mfplat proxy: count=%u (saved %.1f MB; sizes: %s).",
                cnt,
                static_cast<double>(saved) / (1024.0 * 1024.0),
                size_list.empty() ? "n/a" : size_list.c_str());
            Logger::instance().flush();
        }
    }
}

void FlowBridge::tick(const FlowConfig& cfg, uint64_t now_ms, bool& out_load_finished_event) {
    out_load_finished_event = false;

    if (cfg.enabled) {
        hide_splash_windows_if_needed(cfg);
    }

    if (!syms_.can_read_loading_state()) {
        // Fail closed on missing/broken loading symbols so startup video skipping never stays armed without disarm signals.
        sync_mfplat_startup_skip(cfg, true);
        return;
    }

    probe_resource_loader_once(cfg);

    uint8_t load_state = 0;
    bool world_entered = false;
    uint8_t ui_phase = 0xFF;
    if (!read_engine_state(load_state, world_entered, ui_phase)) {
        restore_all_boosts();
        // Do not actively re-arm mfplat when engine state is not yet readable (early boot before g_game_client exists).
        return;
    }

    sync_dialogue_fast_forward(cfg, world_entered, ui_phase);

    if (!world_entered && ui_phase != 0xFF && ui_phase != last_logged_ui_phase_ && ui_phase_log_count_ < 16u) {
        last_logged_ui_phase_ = ui_phase;
        ++ui_phase_log_count_;
        Logger::instance().info("Startup uiPhase=0x%02X (loadState=%u/%u).",
            static_cast<unsigned>(ui_phase),
            static_cast<unsigned>(load_state),
            static_cast<unsigned>(syms_.loading_terminal_state));
    }

    const bool any_boost =
        cfg.boost_streaming_budgets ||
        cfg.actor_login_per_frame ||
        cfg.fast_pso_hold;

    const LoadTickOutput lout = load_sm_.update(
        cfg.enabled,
        any_boost,
        load_state,
        syms_.loading_terminal_state,
        now_ms);

    if (lout.load_started) {
        g_pass1_last_skipped_stage.store(0u, std::memory_order_release);
        std::lock_guard<std::mutex> lk(boost_mu_);
        last_logged_boosted_seq_handle_ = -1;
        last_logged_boosted_seq_stage_ = 0;
    } else if (lout.pass_wrapped || lout.load_finished) {
        std::lock_guard<std::mutex> lk(boost_mu_);
        last_logged_boosted_seq_handle_ = -1;
        last_logged_boosted_seq_stage_ = 0;
    }

    if (!world_entered && load_sm_.completed_loads() <= 1u) {
        ensure_terrain_vtable_hooked(cfg);
    }

    LoadingFlagsDiag cur_lf{};
    if (load_sm_.is_loading() && !world_entered && load_sm_.completed_loads() == 1u) {
        seh_read_loading_flags(syms_, cur_lf);
    }

    const bool allow_pass1_skip =
        terrain_vtable_hooked_.load(std::memory_order_acquire) &&
        g_pass1_last_skipped_stage.load(std::memory_order_acquire) < 16u &&
        should_arm_pass1_terrain_skip(
            cfg.enabled,
            cfg.skip_pass1_terrain_wait,
            load_sm_.is_loading(),
            world_entered,
            load_sm_.completed_loads(),
            load_sm_.current_pass(),
            load_sm_.max_stage_seen_in_load(),
            cur_lf.has_flags,
            cur_lf.map_id);
    g_allow_pass1_terrain_skip.store(allow_pass1_skip, std::memory_order_release);

    const uint32_t cur_pass1_skips = g_pass1_terrain_skips.load(std::memory_order_relaxed);
    if (cur_pass1_skips > last_logged_pass1_skips_) {
        last_logged_pass1_skips_ = cur_pass1_skips;
        Logger::instance().info(
            "Skipped Pass 1 terrain collision wait via cloned vtable (total=%u, loadState=%u/%u).",
            cur_pass1_skips,
            static_cast<unsigned>(load_state),
            static_cast<unsigned>(syms_.loading_terminal_state));
    }

    if (lout.boost_action == BoostAction::Apply) {
        apply_loading_boosts(cfg);
    } else if (lout.boost_action == BoostAction::Restore) {
        restore_all_boosts();
    } else if (load_sm_.is_boost_applied()) {
        reconcile_active_boosts(cfg);
    }

    // Disarm startup video skipping permanently as soon as a save/New-Game load starts (completed_loads >= 1) or world is entered.
    const bool disarm_movies = world_entered || (lout.load_started && load_sm_.completed_loads() >= 1u);
    sync_mfplat_startup_skip(cfg, disarm_movies);

    if (lout.load_started) {
        stage_profiler_.begin_load(load_state, now_ms);
        pass_profiler_.begin_load(load_state, now_ms);
        stage13_start_ms_ = (load_state == 13u) ? now_ms : 0;
        stage13_diag_logged_ = false;
        stage22_start_ms_ = (load_state == 22u) ? now_ms : 0;
        stage22_diag_logged_ = false;
        LoadingFlagsDiag lf{};
        seh_read_loading_flags(syms_, lf);
        if (lf.has_flags) {
            Logger::instance().info(
                "Loading started (state=%u/%u, completedLoads=%u, map=0x%X f251=%u f252=%u f253=%u mode=0x%02X).",
                static_cast<unsigned>(load_state),
                static_cast<unsigned>(syms_.loading_terminal_state),
                load_sm_.completed_loads(),
                lf.map_id,
                static_cast<unsigned>(lf.f251),
                static_cast<unsigned>(lf.f252),
                static_cast<unsigned>(lf.f253),
                static_cast<unsigned>(lf.mode_cb));
        } else {
            Logger::instance().info("Loading started (state=%u/%u, completedLoads=%u).",
                static_cast<unsigned>(load_state),
                static_cast<unsigned>(syms_.loading_terminal_state),
                load_sm_.completed_loads());
        }
    } else if (lout.pass_wrapped) {
        pass_profiler_.finish_load(now_ms);
        const std::string pass_summary = pass_profiler_.format_summary(50);
        LoadingFlagsDiag lf{};
        seh_read_loading_flags(syms_, lf);
        if (lf.has_flags) {
            Logger::instance().info(
                "Loading Pass %u finished in %llu ms (pass1TerrainSkips=%u; nextPass map=0x%X f251=%u f252=%u f253=%u mode=0x%02X). Stages: %s",
                lout.completed_pass,
                static_cast<unsigned long long>(lout.completed_pass_duration_ms),
                g_pass1_terrain_skips.load(std::memory_order_relaxed),
                lf.map_id,
                static_cast<unsigned>(lf.f251),
                static_cast<unsigned>(lf.f252),
                static_cast<unsigned>(lf.f253),
                static_cast<unsigned>(lf.mode_cb),
                pass_summary.empty() ? "none>=50ms" : pass_summary.c_str());
        } else {
            Logger::instance().info(
                "Loading Pass %u finished in %llu ms (pass1TerrainSkips=%u). Stages: %s",
                lout.completed_pass,
                static_cast<unsigned long long>(lout.completed_pass_duration_ms),
                g_pass1_terrain_skips.load(std::memory_order_relaxed),
                pass_summary.empty() ? "none>=50ms" : pass_summary.c_str());
        }
        Logger::instance().flush();
        pass_profiler_.begin_load(load_state, now_ms);
        stage_profiler_.sample(load_state, now_ms);
        stage13_start_ms_ = (load_state == 13u) ? now_ms : 0;
        stage13_diag_logged_ = false;
        stage22_start_ms_ = (load_state == 22u) ? now_ms : 0;
        stage22_diag_logged_ = false;
    } else if (load_sm_.is_loading()) {
        stage_profiler_.sample(load_state, now_ms);
        pass_profiler_.sample(load_state, now_ms);
        if (load_state == 13u) {
            if (stage13_start_ms_ == 0) {
                stage13_start_ms_ = now_ms;
            } else if (!stage13_diag_logged_ && now_ms >= stage13_start_ms_ && (now_ms - stage13_start_ms_) >= 1000u) {
                stage13_diag_logged_ = true;
                Stage13SubGateDiag s13{};
                seh_read_stage13_subgates(syms_, s13);
                if (s13.has_sync_mgr) {
                    Logger::instance().info(
                        "Stage 13 stall diag (pass=%u, elapsed>=1000ms): sync4F8=%u sync4F9=%u syncPending=%u.",
                        load_sm_.current_pass(),
                        static_cast<unsigned>(s13.sync_4f8),
                        static_cast<unsigned>(s13.sync_4f9),
                        s13.sync_pending_508);
                }
            }
        } else {
            stage13_start_ms_ = 0;
        }
        if (load_state == 22u) {
            if (stage22_start_ms_ == 0) {
                stage22_start_ms_ = now_ms;
            } else if (!stage22_diag_logged_ && now_ms >= stage22_start_ms_ && (now_ms - stage22_start_ms_) >= 1000u) {
                stage22_diag_logged_ = true;
                Stage22SubGateDiag s22{};
                seh_read_stage22_subgates(syms_, s22);
                const std::string pso_str = s22.has_pso_pending ? std::to_string(s22.pso_pending) : "n/a";
                const std::string act_str = s22.has_blocking_actors ? std::to_string(s22.blocking_actors) : "n/a";
                const std::string seq_str = s22.has_seq_handle ? std::to_string(s22.seq_handle) : "n/a";
                const std::string act20_str = s22.has_act20 ? std::to_string(s22.act20) : "n/a";
                char hold_buf[32]{};
                if (s22.has_pso_hold) {
                    std::snprintf(hold_buf, sizeof(hold_buf), "%.2fs", static_cast<double>(s22.pso_hold_sec));
                } else {
                    std::snprintf(hold_buf, sizeof(hold_buf), "n/a");
                }
                Logger::instance().info(
                    "Stage 22 stall diag (pass=%u, elapsed>=1000ms): psoPending=%s blockingActors=%s act20=%s seqHandle=%s psoHold=%s.",
                    load_sm_.current_pass(),
                    pso_str.c_str(),
                    act_str.c_str(),
                    act20_str.c_str(),
                    seq_str.c_str(),
                    hold_buf);
            }
        } else {
            stage22_start_ms_ = 0;
        }
    }

    const bool is_seq_accel_stage = (load_state == 4u || load_state == 10u || load_state == 22u);
    if (cfg.enabled && cfg.fast_loading_sequence && cfg.loading_sequence_speed > 1 &&
        load_sm_.is_loading() && is_seq_accel_stage && syms_.seq_speed_offsets_verified) {
        int32_t boosted_h = -1;
        uint8_t boosted_stage = 0;
        float orig_spd = 1.0f;
        float applied_spd = 1.0f;
        const SeqSpeedBoostStatus st = seh_boost_loading_sequence_speed(
            syms_, cfg.loading_sequence_speed, boosted_h, boosted_stage, orig_spd, applied_spd);
        if (st == SeqSpeedBoostStatus::Boosted) {
            bool log_new = false;
            uint32_t total_accel = 0;
            {
                std::lock_guard<std::mutex> lk(boost_mu_);
                if (boosted_seq_handle_ != boosted_h) {
                    if (boosted_seq_handle_ != -1) {
                        seh_restore_loading_sequence_speed(syms_, boosted_seq_handle_, boosted_seq_orig_speed_);
                    }
                    boosted_seq_handle_ = boosted_h;
                    boosted_seq_orig_speed_ = orig_spd;
                }
                if (last_logged_boosted_seq_handle_ != boosted_h || last_logged_boosted_seq_stage_ != boosted_stage) {
                    last_logged_boosted_seq_handle_ = boosted_h;
                    last_logged_boosted_seq_stage_ = boosted_stage;
                    ++loading_sequences_accelerated_;
                    total_accel = loading_sequences_accelerated_;
                    log_new = true;
                }
            }
            if (log_new) {
                Logger::instance().info(
                    "Accelerated Stage %u loading sequence handle=%d playSpeed %.2fx -> %.1fx (pass=%u, total=%u).",
                    static_cast<unsigned>(boosted_stage),
                    boosted_h,
                    static_cast<double>(orig_spd),
                    static_cast<double>(applied_spd),
                    load_sm_.current_pass(),
                    total_accel);
            }
        } else if (st == SeqSpeedBoostStatus::GateOrLookupFailed) {
            std::lock_guard<std::mutex> lk(boost_mu_);
            if (boosted_seq_handle_ != -1) {
                seh_restore_loading_sequence_speed(syms_, boosted_seq_handle_, boosted_seq_orig_speed_);
                boosted_seq_handle_ = -1;
                boosted_seq_orig_speed_ = 1.0f;
            }
        }
    } else {
        std::lock_guard<std::mutex> lk(boost_mu_);
        if (boosted_seq_handle_ != -1) {
            seh_restore_loading_sequence_speed(syms_, boosted_seq_handle_, boosted_seq_orig_speed_);
            boosted_seq_handle_ = -1;
            boosted_seq_orig_speed_ = 1.0f;
        }
    }

    if (cfg.enabled && cfg.skip_phase_waits && load_sm_.is_loading() && syms_.seq_wait_offsets_verified) {
        uint8_t skipped_stage = 0;
        if (seh_try_skip_phase_wait(syms_, skipped_stage)) {
            ++phase_waits_skipped_;
            Logger::instance().info("Skipped loading sequence wait at stage %u (total=%u).",
                static_cast<unsigned>(skipped_stage),
                phase_waits_skipped_);
        }
    }

    if (cfg.enabled && cfg.loading_artwork_cover) {
        update_active_loading_area(cfg, world_entered, now_ms);
    }

    if (lout.load_finished) {
        stage_profiler_.finish_load(now_ms);
        pass_profiler_.finish_load(now_ms);
        if (lout.completed_pass > 1u) {
            const std::string last_pass_summary = pass_profiler_.format_summary(50);
            Logger::instance().info(
                "Loading Pass %u finished in %llu ms. Stages: %s",
                lout.completed_pass,
                static_cast<unsigned long long>(lout.completed_pass_duration_ms),
                last_pass_summary.empty() ? "none>=50ms" : last_pass_summary.c_str());
        }
        const std::string stage_summary = stage_profiler_.format_summary(50);
        Logger::instance().info(
            "Loading finished in %llu ms (completed loads=%u, passes=%u, phaseWaitsSkipped=%u, seqAccel=%u, pass1TerrainSkips=%u). Stages: %s",
            static_cast<unsigned long long>(lout.finished_duration_ms),
            load_sm_.completed_loads(),
            lout.completed_pass,
            phase_waits_skipped_,
            loading_sequences_accelerated_,
            g_pass1_terrain_skips.load(std::memory_order_relaxed),
            stage_summary.empty() ? "none>=50ms" : stage_summary.c_str());
        Logger::instance().flush();
        stage13_start_ms_ = 0;
        stage13_diag_logged_ = false;
        stage22_start_ms_ = 0;
        stage22_diag_logged_ = false;
        if (world_entered) {
            out_load_finished_event = true;
        }
    }
}

void FlowBridge::ensure_area_landmarks_cached() {
    if (area_landmarks_loaded_ || !art_archive_.is_indexed() || art_archive_.entry_count() == 0u) {
        return;
    }
    const uint64_t now_ms = GetTickCount64();
    if (last_landmark_build_attempt_ms_ != 0u && now_ms >= last_landmark_build_attempt_ms_ &&
        (now_ms - last_landmark_build_attempt_ms_) < 2000u) {
        return;
    }
    last_landmark_build_attempt_ms_ = now_ms;
    if (!syms_.g_l10n_mgr || !syms_.g_knowledge_info_mgr || !syms_.g_node_info_mgr) {
        return;
    }
    L10nPoolView l10n{};
    InfoMgrView kn_view{};
    InfoMgrView node_view{};
    if (!seh_get_l10n_pool(syms_.g_l10n_mgr, l10n) ||
        !seh_get_info_mgr_view(syms_.g_knowledge_info_mgr, kn_view) ||
        !seh_get_info_mgr_view(syms_.g_node_info_mgr, node_view)) {
        return;
    }

    char str_buf[512];
    char loc_buf[1024];

    // Fallback map (lower(kname) -> kn_idx) for NodeInfo entries whose +0x1A knowledge_idx is 0xFFFF.
    std::unordered_map<std::string, uint32_t> kn_by_lower_name;
    kn_by_lower_name.reserve(2048);
    const uint32_t kn_limit = std::min<uint32_t>(kn_view.count, 0xFFFFu);
    for (uint32_t ki = 0; ki < kn_limit; ++ki) {
        const uint8_t* knp = nullptr;
        const uint8_t* kimg = nullptr;
        const uint8_t* ltitle = nullptr;
        const uint8_t* ldesc = nullptr;
        if (!seh_read_knowledge_node_loc(kn_view, ki, knp, kimg, ltitle, ldesc)) {
            continue;
        }
        size_t klen = 0;
        if (seh_read_pa_string(knp, str_buf, sizeof(str_buf), klen)) {
            std::string lk = to_lower_ascii_str(std::string(str_buf, klen));
            if (lk.rfind("knowledge_", 0) == 0) {
                kn_by_lower_name.emplace(std::move(lk), ki);
            }
        }
    }

    std::vector<AreaArtworkLandmark> built;
    built.reserve(node_view.count);

    auto resolve_art_key = [&](const uint8_t* kimg, const std::string& kname, const std::string& nname) -> std::string {
        size_t imglen = 0;
        if (kimg && seh_read_pa_string(kimg, str_buf, sizeof(str_buf), imglen)) {
            std::string raw_img = to_lower_ascii_str(std::string(str_buf, imglen));
            const size_t slash = raw_img.find_last_of("/\\");
            if (slash != std::string::npos) {
                raw_img = raw_img.substr(slash + 1);
            }
            const size_t dot = raw_img.find_last_of('.');
            if (dot != std::string::npos) {
                raw_img = raw_img.substr(0, dot);
            }
            if (!raw_img.empty() && art_archive_.has_art(raw_img)) {
                return raw_img;
            }
        }
        const std::string lk = to_lower_ascii_str(kname);
        const std::string ln = to_lower_ascii_str(nname);
        const std::string candidates[] = {
            "cd_knowledgeimage_" + lk,
            "cd_knowledgeimage_" + ln,
            "cd_knowledgeimage_knowledge_" + ln,
            (lk.rfind("knowledge_", 0) == 0) ? ("cd_knowledgeimage_" + lk.substr(10)) : std::string(),
        };
        for (const std::string& cand : candidates) {
            if (!cand.empty() && art_archive_.has_art(cand)) {
                return cand;
            }
        }
        return {};
    };

    // Walk ALL NodeInfoManager entries; follow NodeInfo +0x1A -> KnowledgeInfoManager (with name fallback),
    // and keep every named landmark so major camps/towns always match even if their art borrows a neighbor's scenic card.
    size_t direct_art_count = 0;
    for (uint32_t ni = 0; ni < node_view.count; ++ni) {
        const uint8_t* nnp = nullptr;
        uint16_t kn_idx = 0xFFFFu;
        float nx = 0.0f, ny = 0.0f, nz = 0.0f;
        if (!seh_read_node_pos(node_view, ni, nnp, kn_idx, nx, ny, nz) ||
            !is_valid_world_coord(nx, ny, nz)) {
            continue;
        }
        size_t nlen = 0;
        std::string nname;
        if (seh_read_pa_string(nnp, str_buf, sizeof(str_buf), nlen)) {
            nname.assign(str_buf, nlen);
        }

        uint32_t resolved_kn = (kn_idx != 0xFFFFu && kn_idx < kn_view.count) ? static_cast<uint32_t>(kn_idx) : 0xFFFFFFFFu;
        if (resolved_kn == 0xFFFFFFFFu && !nname.empty()) {
            const auto kit = kn_by_lower_name.find("knowledge_" + to_lower_ascii_str(nname));
            if (kit != kn_by_lower_name.end()) {
                resolved_kn = kit->second;
            }
        }
        if (resolved_kn == 0xFFFFFFFFu) {
            continue;
        }

        const uint8_t* knp = nullptr;
        const uint8_t* kimg = nullptr;
        const uint8_t* ltitle = nullptr;
        const uint8_t* ldesc = nullptr;
        if (!seh_read_knowledge_node_loc(kn_view, resolved_kn, knp, kimg, ltitle, ldesc)) {
            continue;
        }
        size_t klen = 0;
        std::string kname;
        if (seh_read_pa_string(knp, str_buf, sizeof(str_buf), klen)) {
            kname.assign(str_buf, klen);
        }

        size_t tlen = 0;
        std::wstring wtitle;
        if (seh_read_loc_string(l10n, ltitle, loc_buf, sizeof(loc_buf), tlen)) {
            wtitle = sanitize_lore_text(utf8_to_wide_str(std::string(loc_buf, tlen)));
        }
        if (wtitle.empty()) {
            continue;
        }
        size_t dlen = 0;
        std::wstring wdesc;
        if (seh_read_loc_string(l10n, ldesc, loc_buf, sizeof(loc_buf), dlen)) {
            wdesc = sanitize_lore_text(utf8_to_wide_str(std::string(loc_buf, dlen)));
        }

        std::string matched_key = resolve_art_key(kimg, kname, nname);
        if (!matched_key.empty()) {
            ++direct_art_count;
        }

        AreaArtworkLandmark lm{};
        lm.x = nx;
        lm.y = ny;
        lm.z = nz;
        lm.is_sky_island = (matched_key.find("abyssone_") != std::string::npos) ||
                           (to_lower_ascii_str(nname).find("abyssone_") != std::string::npos);
        lm.art_key = std::move(matched_key);
        lm.title = std::move(wtitle);
        lm.desc = std::move(wdesc);
        built.push_back(std::move(lm));
    }

    // For named landmarks without a direct 131,200-byte scenic card, borrow the nearest neighbor's scenic card.
    if (direct_art_count > 0u) {
        for (AreaArtworkLandmark& lm : built) {
            if (!lm.art_key.empty()) {
                continue;
            }
            const AreaArtworkLandmark* best_art = nullptr;
            double best_d2 = std::numeric_limits<double>::max();
            for (const AreaArtworkLandmark& cand : built) {
                if (cand.art_key.empty() || cand.is_sky_island != lm.is_sky_island) {
                    continue;
                }
                const double dx = static_cast<double>(cand.x) - static_cast<double>(lm.x);
                const double dy = static_cast<double>(cand.y) - static_cast<double>(lm.y);
                const double dz = static_cast<double>(cand.z) - static_cast<double>(lm.z);
                const double d2 = dx * dx + dy * dy + dz * dz;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    best_art = &cand;
                }
            }
            if (best_art) {
                lm.art_key = best_art->art_key;
            }
        }
    }

    if (!built.empty()) {
        area_landmarks_ = std::move(built);
        area_landmarks_loaded_ = true;
        Logger::instance().info(
            "Area artwork landmarks cached: %zu (%zu direct scenic art, from %zu indexed PAZ artworks).",
            area_landmarks_.size(),
            direct_art_count,
            art_archive_.entry_count());
    }
}

void FlowBridge::update_active_loading_area(const FlowConfig& cfg, bool world_entered, uint64_t now_ms) {
    (void)cfg;
    if (!art_archive_.is_indexed()) {
        if (!prewarm_running_.load(std::memory_order_acquire) && !game_root_dir_.empty()) {
            const size_t indexed = art_archive_.index_from_game_root(game_root_dir_);
            Logger::instance().info("Lazily indexed %zu local PAZ artwork entries.", indexed);
        } else {
            return;
        }
    }
    if (!area_landmarks_loaded_) {
        ensure_area_landmarks_cached();
    }

    const bool in_load = load_sm_.is_loading();
    if (!in_load) {
        if (!world_entered || (now_ms >= last_area_poll_ms_ && (now_ms - last_area_poll_ms_) < 250u)) {
            return;
        }
        last_area_poll_ms_ = now_ms;
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        if (seh_read_player_world_pos(syms_, px, py, pz)) {
            has_last_player_pos_ = true;
            last_player_x_ = px;
            last_player_y_ = py;
            last_player_z_ = pz;
        }
        return;
    }

    // During a loading screen: map_id == 1 is the Pywel open world; map_id == 0 (boot) and map_id == 3
    // (Pass 1 transition map) use non-Pywel coordinates near Navra Island, so show splashscreen_0 until map_id == 1.
    LoadingFlagsDiag lf{};
    seh_read_loading_flags(syms_, lf);
    const bool is_pywel_world = lf.has_flags && (lf.map_id == 1u);

    float target_x = 0.0f, target_y = 0.0f, target_z = 0.0f;
    bool have_dest = false;
    bool have_coord = false;
    if (is_pywel_world) {
        have_dest = seh_read_loading_target_pos(syms_, target_x, target_y, target_z);
        have_coord = have_dest;
        if (!have_coord && has_last_player_pos_) {
            target_x = last_player_x_;
            target_y = last_player_y_;
            target_z = last_player_z_;
            have_coord = true;
        }
    }

    std::string chosen_key;
    std::wstring chosen_title;
    std::wstring chosen_desc;
    double matched_dist = -1.0;
    if (have_coord && !area_landmarks_.empty()) {
        if (const AreaArtworkLandmark* best = find_nearest_area_landmark(area_landmarks_, target_x, target_y, target_z)) {
            chosen_key = best->art_key;
            chosen_title = best->title;
            chosen_desc = best->desc;
            const double dx = static_cast<double>(best->x) - static_cast<double>(target_x);
            const double dy = static_cast<double>(best->y) - static_cast<double>(target_y);
            const double dz = static_cast<double>(best->z) - static_cast<double>(target_z);
            matched_dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        }
    }
    if (chosen_key.empty() && art_archive_.has_art("splashscreen_0")) {
        chosen_key = "splashscreen_0";
    }

    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(boost_mu_);
        if (active_loading_art_key_ != chosen_key) {
            changed = true;
        }
        active_loading_art_key_ = chosen_key;
        active_loading_area_title_ = std::move(chosen_title);
        active_loading_area_desc_ = std::move(chosen_desc);
    }
    if (changed && !chosen_key.empty()) {
        Logger::instance().info("Loading cover artwork selected: key=%s (source=%s, map=0x%X, pos=(%.0f,%.0f,%.0f), dist=%.0f).",
            chosen_key.c_str(),
            have_dest ? "dest" : (have_coord ? "lastPos" : "splash"),
            lf.has_flags ? lf.map_id : 0xFFu,
            static_cast<double>(target_x),
            static_cast<double>(target_y),
            static_cast<double>(target_z),
            matched_dist);
    }
}

DWORD WINAPI FlowBridge::prewarm_thread_proc(LPVOID param) {
    auto* self = reinterpret_cast<FlowBridge*>(param);
    if (self) {
        self->run_asset_prewarm();
    }
    return 0;
}

void FlowBridge::run_asset_prewarm() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    const uint64_t t0 = GetTickCount64();

    // Index local UI artwork manifest (0012\0.pamt + optional DLC) once off the loading critical path (~2 ms).
    if (!stop_prewarm_.load(std::memory_order_acquire)) {
        const size_t indexed = art_archive_.index_from_game_root(game_root_dir_);
        Logger::instance().info("Indexed %zu local PAZ artwork entries in %llu ms.",
            indexed, static_cast<unsigned long long>(GetTickCount64() - t0));
    }

    if (!prewarm_disk_assets_) {
        prewarm_running_.store(false, std::memory_order_release);
        return;
    }

    const uint64_t cap_bytes = static_cast<uint64_t>(prewarm_cap_mb_) * 1024ull * 1024ull;

    std::vector<uint8_t> scratch(kPrewarmChunkBytes);
    uint64_t total_bytes = 0;
    uint32_t file_count = 0;

    // 1. Pre-warm boot metadata under <game_root>\meta\ and dlc\*\meta\.
    prewarm_directory_matching(game_root_dir_ + L"\\meta", L"*", 0, scratch, stop_prewarm_, total_bytes, cap_bytes, file_count);
    prewarm_directory_matching(game_root_dir_ + L"\\dlc\\dlc_01\\meta", L"*", 0, scratch, stop_prewarm_, total_bytes, cap_bytes, file_count);

    // 2. Pre-warm archive mount tables (0.pamt) across numbered archive directories 0000..0040.
    WIN32_FIND_DATAW fd{};
    HANDLE hdir = FindFirstFileW((game_root_dir_ + L"\\00*").c_str(), &fd);
    std::vector<std::wstring> archive_dirs;
    if (hdir != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                archive_dirs.push_back(game_root_dir_ + L"\\" + fd.cFileName);
            }
        } while (FindNextFileW(hdir, &fd));
        FindClose(hdir);
    }
    std::sort(archive_dirs.begin(), archive_dirs.end());

    for (const auto& dir : archive_dirs) {
        if (stop_prewarm_.load(std::memory_order_acquire) || total_bytes >= cap_bytes) {
            break;
        }
        prewarm_single_file(dir + L"\\0.pamt", 0, scratch, stop_prewarm_, total_bytes, cap_bytes, file_count);
    }

    // 3. Pre-warm PSO cache files in bin64 if present.
    prewarm_directory_matching(game_root_dir_ + L"\\bin64", L"*pso*", 0, scratch, stop_prewarm_, total_bytes, cap_bytes, file_count);
    prewarm_directory_matching(game_root_dir_ + L"\\bin64", L"*.cache", 0, scratch, stop_prewarm_, total_bytes, cap_bytes, file_count);

    // 4. Pre-warm .paz headers (first 256 KB per archive) to warm NTFS metadata and archive TOCs.
    for (const auto& dir : archive_dirs) {
        if (stop_prewarm_.load(std::memory_order_acquire) || total_bytes >= cap_bytes) {
            break;
        }
        prewarm_directory_matching(dir, L"*.paz", kPazHeaderPrewarmBytes, scratch, stop_prewarm_, total_bytes, cap_bytes, file_count);
    }

    const uint64_t elapsed = GetTickCount64() - t0;
    prewarm_files_.store(file_count, std::memory_order_release);
    prewarm_bytes_.store(total_bytes, std::memory_order_release);
    prewarm_ms_.store(elapsed, std::memory_order_release);
    prewarm_done_.store(true, std::memory_order_release);
    prewarm_running_.store(false, std::memory_order_release);

    Logger::instance().info(
        "Archive header preload completed: %u files (%.1f MB) in %llu ms.",
        file_count,
        static_cast<double>(total_bytes) / (1024.0 * 1024.0),
        static_cast<unsigned long long>(elapsed));
    Logger::instance().flush();
}

FlowDiagnostics FlowBridge::get_diagnostics() const noexcept {
    FlowDiagnostics d{};
    d.symbols_ready = syms_.can_read_loading_state();
    d.resolved_symbols = syms_.resolved_core_count;
    d.total_symbols = syms_.total_core_count;

    d.applied_task_workers = applied_task_workers_;
    d.task_workers_written = task_workers_written_;
    d.logical_cpus = logical_cpus_;

    d.prewarm_running = prewarm_running_.load(std::memory_order_acquire);
    d.prewarm_done = prewarm_done_.load(std::memory_order_acquire);
    d.prewarm_files = prewarm_files_.load(std::memory_order_acquire);
    d.prewarm_bytes = prewarm_bytes_.load(std::memory_order_acquire);
    d.prewarm_ms = prewarm_ms_.load(std::memory_order_acquire);

    d.splash_hidden = splash_hidden_;
    d.seq_wait_offsets_verified = syms_.seq_wait_offsets_verified;
    d.phase_waits_skipped = phase_waits_skipped_;
    d.seq_speed_offsets_verified = syms_.seq_speed_offsets_verified;
    {
        std::lock_guard<std::mutex> lk(boost_mu_);
        d.loading_sequences_accelerated = loading_sequences_accelerated_;
    }
    d.terrain_vtable_hooked = terrain_vtable_hooked_.load(std::memory_order_acquire);
    d.pass1_terrain_skips = g_pass1_terrain_skips.load(std::memory_order_relaxed);
    d.pso_hold_resolved = (syms_.g_stage22_pso_hold_sec != nullptr);
    d.dialogue_ff_verified = syms_.dialogue_ff_verified;
    {
        std::lock_guard<std::mutex> lk(boost_mu_);
        d.dialogue_ff_applied = dialogue_ff_applied_;
        d.dialogue_ff_vanilla_speed = dialogue_ff_orig_speed_;
    }
    if (HMODULE mf = GetModuleHandleW(L"mfplat.dll")) {
        using GetStatsFn = void(__cdecl*)(uint32_t*, uint64_t*, uint32_t*, uint32_t);
        auto get_fn = reinterpret_cast<GetStatsFn>(GetProcAddress(mf, "NaxMfPlat_GetSkipStats"));
        if (get_fn) {
            d.mfplat_proxy_active = true;
            get_fn(&d.skipped_startup_videos, &d.skipped_video_bytes, nullptr, 0);
        }
    }

    d.in_loading = load_sm_.is_loading();
    {
        std::lock_guard<std::mutex> lk(boost_mu_);
        d.boosts_active = saved_.active;
    }
    d.loading_state = load_sm_.last_loading_state();
    d.terminal_state = syms_.loading_terminal_state;
    d.active_load_ms = load_sm_.active_load_elapsed_ms(GetTickCount64());
    d.last_load_ms = load_sm_.last_load_duration_ms();
    d.total_loads = load_sm_.completed_loads();

    d.resource_loader_probed = resource_loader_probed_;
    d.resource_loader_found = resource_loader_found_;
    d.resource_loader_offset = resource_loader_offset_;
    d.resource_loader_workers = resource_loader_workers_;

    d.art_index_count = static_cast<uint32_t>(art_archive_.entry_count());
    d.area_landmark_count = static_cast<uint32_t>(area_landmarks_.size());
    {
        std::lock_guard<std::mutex> lk(boost_mu_);
        d.loading_art_key = active_loading_art_key_;
        d.loading_area_title = active_loading_area_title_;
        d.loading_area_desc = active_loading_area_desc_;
    }
    return d;
}

} // namespace nax::flow
