#include <windows.h>
#include <mfobjects.h>
#include <objidl.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <fstream>
#include <mutex>
#include <new>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "mfplat_exports.inc"
#include "blank_mp4.inc"

namespace {

constexpr uint32_t kMaxRecordedSkippedVideos = 8;
constexpr uint32_t kMaxAutoFuseSkippedVideos = 8;
constexpr uint64_t kAutoFuseWindowMs = 60000;

HMODULE g_self_module = nullptr;
HMODULE g_real_mfplat = nullptr;
INIT_ONCE g_mfplat_init_once = INIT_ONCE_STATIC_INIT;
INIT_ONCE g_policy_init_once = INIT_ONCE_STATIC_INIT;

uint64_t g_attach_tick_ms = 0;
std::mutex g_policy_mu;
std::atomic<bool> g_startup_skip_enabled{false};
bool g_explicit_override = false;

std::atomic<uint32_t> g_skipped_count{0};
std::atomic<uint64_t> g_saved_bytes{0};
std::mutex g_stats_mu;
uint32_t g_skipped_sizes[kMaxRecordedSkippedVideos]{};
uint32_t g_skipped_sizes_count = 0;

using MFCreateMFByteStreamOnStreamFn = HRESULT(STDAPICALLTYPE*)(IStream*, IMFByteStream**);
std::atomic<MFCreateMFByteStreamOnStreamFn> g_real_create_bs_on_stream{nullptr};

std::wstring to_lower_w(std::wstring s) {
    for (wchar_t& c : s) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return s;
}

std::string to_lower_ascii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

std::string_view trim_sv(std::string_view s) noexcept {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return s;
}

std::wstring get_module_path(HMODULE mod) {
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        const DWORD len = GetModuleFileNameW(mod, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) {
            return {};
        }
        if (len < buf.size() - 1) {
            return std::wstring(buf.data(), len);
        }
        if (buf.size() >= 32768) {
            return {};
        }
        buf.resize(buf.size() * 2);
    }
}

std::wstring get_self_dir() {
    const std::wstring path = get_module_path(g_self_module);
    if (path.empty()) {
        return L".";
    }
    const size_t slash = path.find_last_of(L"\\/");
    return (slash != std::wstring::npos) ? path.substr(0, slash) : L".";
}

bool is_game_host_process() {
    const std::wstring exe = to_lower_w(get_module_path(nullptr));
    const size_t slash = exe.find_last_of(L"\\/");
    const std::wstring base = (slash != std::wstring::npos) ? exe.substr(slash + 1) : exe;
    return base == L"crimsondesert.exe";
}

std::wstring get_system_mfplat_path() {
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        const UINT len = GetSystemDirectoryW(buf.data(), static_cast<UINT>(buf.size()));
        if (len == 0) {
            return L"C:\\Windows\\System32\\mfplat.dll";
        }
        if (len < buf.size() - 1) {
            std::wstring path(buf.data(), len);
            path += L"\\mfplat.dll";
            return path;
        }
        if (buf.size() >= 32768) {
            return L"C:\\Windows\\System32\\mfplat.dll";
        }
        buf.resize(buf.size() * 2);
    }
}

bool parse_ini_bool(std::string_view raw, bool& out_val) noexcept {
    const std::string low = to_lower_ascii(trim_sv(raw));
    if (low == "1" || low == "true" || low == "yes" || low == "on") {
        out_val = true;
        return true;
    }
    if (low == "0" || low == "false" || low == "no" || low == "off") {
        out_val = false;
        return true;
    }
    return false;
}

bool read_skip_startup_cinematics_from_ini() {
    const std::wstring dir = get_self_dir();
    std::ifstream in(dir + L"\\NaxFlow.ini", std::ios::binary);
    if (!in.is_open()) {
        // Also support bin64\plugins\NaxFlow.ini when NaxFlow.asi is placed in plugins\.
        in.open(dir + L"\\plugins\\NaxFlow.ini", std::ios::binary);
    }
    if (!in.is_open()) {
        return true; // Default ON on first launch before NaxFlow.ini is created.
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    std::string content = ss.str();
    std::string_view sv(content);
    if (sv.size() >= 3 &&
        static_cast<uint8_t>(sv[0]) == 0xEF &&
        static_cast<uint8_t>(sv[1]) == 0xBB &&
        static_cast<uint8_t>(sv[2]) == 0xBF) {
        sv.remove_prefix(3);
    }

    bool enabled = true;
    bool skip_cinematics = true;
    size_t pos = 0;
    while (pos < sv.size()) {
        size_t eol = sv.find('\n', pos);
        if (eol == std::string_view::npos) {
            eol = sv.size();
        }
        std::string_view line = trim_sv(sv.substr(pos, eol - pos));
        pos = (eol < sv.size()) ? (eol + 1) : sv.size();
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        const std::string key = to_lower_ascii(trim_sv(line.substr(0, eq)));
        std::string_view val = line.substr(eq + 1);
        const size_t semi = val.find(';');
        if (semi != std::string_view::npos) {
            val = val.substr(0, semi);
        }
        if (key == "enabled") {
            parse_ini_bool(val, enabled);
        } else if (key == "skipstartupcinematics") {
            parse_ini_bool(val, skip_cinematics);
        }
    }
    return enabled && skip_cinematics;
}

BOOL CALLBACK init_startup_policy_once(PINIT_ONCE, PVOID, PVOID*) {
    const bool ini_allow = is_game_host_process() ? read_skip_startup_cinematics_from_ini() : false;
    std::lock_guard<std::mutex> lk(g_policy_mu);
    if (!g_explicit_override) {
        g_startup_skip_enabled.store(ini_allow, std::memory_order_release);
    }
    return TRUE;
}

bool should_replace_startup_video_now() noexcept {
    InitOnceExecuteOnce(&g_policy_init_once, init_startup_policy_once, nullptr, nullptr);
    if (!g_startup_skip_enabled.load(std::memory_order_acquire)) {
        return false;
    }
    // Always enforce the independent clip-count and 60-second safety fuse (even when armed via NaxMfPlat_SetStartupSkip)
    // so a missing/broken AOB or unexpected flow can never skip mid-game cutscenes.
    if (g_skipped_count.load(std::memory_order_acquire) >= kMaxAutoFuseSkippedVideos) {
        return false;
    }
    const uint64_t now = GetTickCount64();
    if (g_attach_tick_ms != 0 && now >= g_attach_tick_ms && (now - g_attach_tick_ms) > kAutoFuseWindowMs) {
        return false;
    }
    return true;
}

bool is_replaceable_mp4_header(const BYTE* pb, ULONG cb) noexcept {
    if (!pb || cb <= sizeof(kBlankMp4Data) || cb < 64u) {
        return false;
    }
    // ISO Base Media File Format (MP4 / MOV) starts with [4-byte box size]['f']['t']['y']['p'].
    return pb[4] == 'f' && pb[5] == 't' && pb[6] == 'y' && pb[7] == 'p';
}

HRESULT __stdcall mfplat_missing_export_stub() noexcept {
    return E_NOTIMPL;
}

// Strict COM wrapper implementing both IMFByteStream and optional delegated IMFAttributes
// so COM IUnknown identity always stays on this proxy and Media Foundation never bypasses Write.
class NaxStartupByteStreamProxy final : public IMFByteStream, public IMFAttributes {
public:
    explicit NaxStartupByteStreamProxy(IMFByteStream* inner) noexcept
        : inner_(inner) {
        if (inner_) {
            inner_->AddRef();
            IMFAttributes* attrs = nullptr;
            if (SUCCEEDED(inner_->QueryInterface(__uuidof(IMFAttributes), reinterpret_cast<void**>(&attrs))) && attrs) {
                inner_attrs_ = attrs;
            }
        }
    }

    ~NaxStartupByteStreamProxy() noexcept {
        if (inner_attrs_) {
            inner_attrs_->Release();
            inner_attrs_ = nullptr;
        }
        if (inner_) {
            inner_->Release();
            inner_ = nullptr;
        }
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) {
            return E_POINTER;
        }
        if (riid == IID_IUnknown || riid == __uuidof(IMFByteStream)) {
            *ppv = static_cast<IMFByteStream*>(this);
            AddRef();
            return S_OK;
        }
        if (riid == __uuidof(IMFAttributes) && inner_attrs_ != nullptr) {
            *ppv = static_cast<IMFAttributes*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&ref_count_));
    }

    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = static_cast<ULONG>(InterlockedDecrement(&ref_count_));
        if (n == 0) {
            delete this;
        }
        return n;
    }

    // IMFByteStream methods
    HRESULT STDMETHODCALLTYPE GetCapabilities(DWORD* pdwCapabilities) override {
        return inner_->GetCapabilities(pdwCapabilities);
    }

    HRESULT STDMETHODCALLTYPE GetLength(QWORD* pqwLength) override {
        return inner_->GetLength(pqwLength);
    }

    HRESULT STDMETHODCALLTYPE SetLength(QWORD qwLength) override {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (state_ == StreamState::Replaced) {
            return S_OK; // Preserve exact substituted 1-frame MP4 length.
        }
        return inner_->SetLength(qwLength);
    }

    HRESULT STDMETHODCALLTYPE GetCurrentPosition(QWORD* pqwPosition) override {
        return inner_->GetCurrentPosition(pqwPosition);
    }

    HRESULT STDMETHODCALLTYPE SetCurrentPosition(QWORD qwPosition) override {
        return inner_->SetCurrentPosition(qwPosition);
    }

    HRESULT STDMETHODCALLTYPE IsEndOfStream(BOOL* pfEndOfStream) override {
        return inner_->IsEndOfStream(pfEndOfStream);
    }

    HRESULT STDMETHODCALLTYPE Read(BYTE* pb, ULONG cb, ULONG* pcbRead) override {
        return inner_->Read(pb, cb, pcbRead);
    }

    HRESULT STDMETHODCALLTYPE BeginRead(BYTE* pb, ULONG cb, IMFAsyncCallback* pCallback, IUnknown* punkState) override {
        return inner_->BeginRead(pb, cb, pCallback, punkState);
    }

    HRESULT STDMETHODCALLTYPE EndRead(IMFAsyncResult* pResult, ULONG* pcbRead) override {
        return inner_->EndRead(pResult, pcbRead);
    }

    HRESULT STDMETHODCALLTYPE Write(const BYTE* pb, ULONG cb, ULONG* pcbWritten) override {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (state_ == StreamState::Replaced) {
            // Consume any follow-up chunks on an already-substituted stream so the 1-frame MP4 stays valid.
            if (pcbWritten) {
                *pcbWritten = cb;
            }
            return S_OK;
        }

        if (state_ == StreamState::Untouched) {
            QWORD cur_pos = 1;
            const bool at_start = SUCCEEDED(inner_->GetCurrentPosition(&cur_pos)) && cur_pos == 0;
            if (at_start && should_replace_startup_video_now() && is_replaceable_mp4_header(pb, cb)) {
                size_t total_written = 0;
                HRESULT hr = S_OK;
                while (total_written < sizeof(kBlankMp4Data)) {
                    ULONG chunk_written = 0;
                    const ULONG remaining = static_cast<ULONG>(sizeof(kBlankMp4Data) - total_written);
                    hr = inner_->Write(kBlankMp4Data + total_written, remaining, &chunk_written);
                    if (FAILED(hr) || chunk_written == 0) {
                        if (SUCCEEDED(hr)) {
                            hr = E_FAIL;
                        }
                        break;
                    }
                    total_written += chunk_written;
                }

                if (SUCCEEDED(hr) && total_written == sizeof(kBlankMp4Data)) {
                    // Truncate any pre-allocated stream size to the exact blank MP4 length.
                    (void)inner_->SetLength(static_cast<QWORD>(sizeof(kBlankMp4Data)));
                    state_ = StreamState::Replaced;
                    {
                        std::lock_guard<std::mutex> slk(g_stats_mu);
                        if (g_skipped_sizes_count < kMaxRecordedSkippedVideos) {
                            g_skipped_sizes[g_skipped_sizes_count++] = cb;
                        }
                    }
                    g_saved_bytes.fetch_add(static_cast<uint64_t>(cb - sizeof(kBlankMp4Data)), std::memory_order_acq_rel);
                    g_skipped_count.fetch_add(1, std::memory_order_acq_rel);
                    if (pcbWritten) {
                        *pcbWritten = cb;
                    }
                    return S_OK;
                }

                // Roll back any partial prefix before falling back so we never corrupt the stream.
                if (total_written > 0) {
                    const HRESULT hr_pos = inner_->SetCurrentPosition(0);
                    const HRESULT hr_len = inner_->SetLength(0);
                    if (FAILED(hr_pos) || FAILED(hr_len)) {
                        state_ = StreamState::Passthrough;
                        if (pcbWritten) {
                            *pcbWritten = 0;
                        }
                        return FAILED(hr) ? hr : E_FAIL;
                    }
                }
            }
            state_ = StreamState::Passthrough;
        }

        return inner_->Write(pb, cb, pcbWritten);
    }

    HRESULT STDMETHODCALLTYPE BeginWrite(const BYTE* pb, ULONG cb, IMFAsyncCallback* pCallback, IUnknown* punkState) override {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (state_ == StreamState::Replaced) {
            return E_NOTIMPL;
        }
        state_ = StreamState::Passthrough;
        return inner_->BeginWrite(pb, cb, pCallback, punkState);
    }

    HRESULT STDMETHODCALLTYPE EndWrite(IMFAsyncResult* pResult, ULONG* pcbWritten) override {
        return inner_->EndWrite(pResult, pcbWritten);
    }

    HRESULT STDMETHODCALLTYPE Seek(
        MFBYTESTREAM_SEEK_ORIGIN SeekOrigin,
        LONGLONG llSeekOffset,
        DWORD dwSeekFlags,
        QWORD* pqwCurrentPosition) override {
        return inner_->Seek(SeekOrigin, llSeekOffset, dwSeekFlags, pqwCurrentPosition);
    }

    HRESULT STDMETHODCALLTYPE Flush() override {
        return inner_->Flush();
    }

    HRESULT STDMETHODCALLTYPE Close() override {
        return inner_->Close();
    }

    // Delegated IMFAttributes methods
    HRESULT STDMETHODCALLTYPE GetItem(REFGUID guidKey, PROPVARIANT* pValue) override {
        return inner_attrs_ ? inner_attrs_->GetItem(guidKey, pValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetItemType(REFGUID guidKey, MF_ATTRIBUTE_TYPE* pType) override {
        return inner_attrs_ ? inner_attrs_->GetItemType(guidKey, pType) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE CompareItem(REFGUID guidKey, REFPROPVARIANT Value, BOOL* pbResult) override {
        return inner_attrs_ ? inner_attrs_->CompareItem(guidKey, Value, pbResult) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE Compare(IMFAttributes* pTheirs, MF_ATTRIBUTES_MATCH_TYPE MatchType, BOOL* pbResult) override {
        return inner_attrs_ ? inner_attrs_->Compare(pTheirs, MatchType, pbResult) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetUINT32(REFGUID guidKey, UINT32* punValue) override {
        return inner_attrs_ ? inner_attrs_->GetUINT32(guidKey, punValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetUINT64(REFGUID guidKey, UINT64* punValue) override {
        return inner_attrs_ ? inner_attrs_->GetUINT64(guidKey, punValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetDouble(REFGUID guidKey, double* pfValue) override {
        return inner_attrs_ ? inner_attrs_->GetDouble(guidKey, pfValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetGUID(REFGUID guidKey, GUID* pguidValue) override {
        return inner_attrs_ ? inner_attrs_->GetGUID(guidKey, pguidValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetStringLength(REFGUID guidKey, UINT32* pcchLength) override {
        return inner_attrs_ ? inner_attrs_->GetStringLength(guidKey, pcchLength) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetString(REFGUID guidKey, LPWSTR pwszValue, UINT32 cchBufSize, UINT32* pcchLength) override {
        return inner_attrs_ ? inner_attrs_->GetString(guidKey, pwszValue, cchBufSize, pcchLength) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetAllocatedString(REFGUID guidKey, LPWSTR* ppwszValue, UINT32* pcchLength) override {
        return inner_attrs_ ? inner_attrs_->GetAllocatedString(guidKey, ppwszValue, pcchLength) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetBlobSize(REFGUID guidKey, UINT32* pcbBlobSize) override {
        return inner_attrs_ ? inner_attrs_->GetBlobSize(guidKey, pcbBlobSize) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetBlob(REFGUID guidKey, UINT8* pBuf, UINT32 cbBufSize, UINT32* pcbBlobSize) override {
        return inner_attrs_ ? inner_attrs_->GetBlob(guidKey, pBuf, cbBufSize, pcbBlobSize) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetAllocatedBlob(REFGUID guidKey, UINT8** ppBuf, UINT32* pcbSize) override {
        return inner_attrs_ ? inner_attrs_->GetAllocatedBlob(guidKey, ppBuf, pcbSize) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetUnknown(REFGUID guidKey, REFIID riid, LPVOID* ppv) override {
        return inner_attrs_ ? inner_attrs_->GetUnknown(guidKey, riid, ppv) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetItem(REFGUID guidKey, REFPROPVARIANT Value) override {
        return inner_attrs_ ? inner_attrs_->SetItem(guidKey, Value) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE DeleteItem(REFGUID guidKey) override {
        return inner_attrs_ ? inner_attrs_->DeleteItem(guidKey) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE DeleteAllItems() override {
        return inner_attrs_ ? inner_attrs_->DeleteAllItems() : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetUINT32(REFGUID guidKey, UINT32 unValue) override {
        return inner_attrs_ ? inner_attrs_->SetUINT32(guidKey, unValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetUINT64(REFGUID guidKey, UINT64 unValue) override {
        return inner_attrs_ ? inner_attrs_->SetUINT64(guidKey, unValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetDouble(REFGUID guidKey, double fValue) override {
        return inner_attrs_ ? inner_attrs_->SetDouble(guidKey, fValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetGUID(REFGUID guidKey, REFGUID guidValue) override {
        return inner_attrs_ ? inner_attrs_->SetGUID(guidKey, guidValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetString(REFGUID guidKey, LPCWSTR wszValue) override {
        return inner_attrs_ ? inner_attrs_->SetString(guidKey, wszValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetBlob(REFGUID guidKey, const UINT8* pBuf, UINT32 cbBufSize) override {
        return inner_attrs_ ? inner_attrs_->SetBlob(guidKey, pBuf, cbBufSize) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE SetUnknown(REFGUID guidKey, IUnknown* pUnknown) override {
        return inner_attrs_ ? inner_attrs_->SetUnknown(guidKey, pUnknown) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE LockStore() override {
        return inner_attrs_ ? inner_attrs_->LockStore() : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE UnlockStore() override {
        return inner_attrs_ ? inner_attrs_->UnlockStore() : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetCount(UINT32* pcItems) override {
        return inner_attrs_ ? inner_attrs_->GetCount(pcItems) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE GetItemByIndex(UINT32 unIndex, GUID* pguidKey, PROPVARIANT* pValue) override {
        return inner_attrs_ ? inner_attrs_->GetItemByIndex(unIndex, pguidKey, pValue) : E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE CopyAllItems(IMFAttributes* pDest) override {
        return inner_attrs_ ? inner_attrs_->CopyAllItems(pDest) : E_NOINTERFACE;
    }

private:
    enum class StreamState : uint8_t {
        Untouched = 0,
        Passthrough = 1,
        Replaced = 2,
    };

    IMFByteStream* inner_ = nullptr;
    IMFAttributes* inner_attrs_ = nullptr;
    LONG ref_count_ = 1;
    std::mutex state_mu_;
    StreamState state_ = StreamState::Untouched;
};

} // namespace

extern "C" {

FARPROC g_mfplat_procs[kMfplatExportCount] = {};

BOOL CALLBACK init_real_mfplat_once(PINIT_ONCE, PVOID, PVOID*) {
    const FARPROC fallback = reinterpret_cast<FARPROC>(&mfplat_missing_export_stub);
    const std::wstring sys_path = get_system_mfplat_path();
    g_real_mfplat = LoadLibraryW(sys_path.c_str());

    for (size_t i = 0; i < kMfplatExportCount; ++i) {
        FARPROC proc = nullptr;
        if (g_real_mfplat) {
            if (kMfplatExports[i].name) {
                proc = GetProcAddress(g_real_mfplat, kMfplatExports[i].name);
            } else {
                proc = GetProcAddress(g_real_mfplat, MAKEINTRESOURCEA(kMfplatExports[i].ordinal));
            }
        }
        if (kMfplatExports[i].name && std::strcmp(kMfplatExports[i].name, "MFCreateMFByteStreamOnStream") == 0) {
            g_real_create_bs_on_stream.store(
                reinterpret_cast<MFCreateMFByteStreamOnStreamFn>(proc),
                std::memory_order_release);
        }
        if (!proc) {
            proc = fallback;
        }
        InterlockedExchangePointer(reinterpret_cast<PVOID*>(&g_mfplat_procs[i]), reinterpret_cast<PVOID>(proc));
    }
    return TRUE;
}

FARPROC mfplat_resolve_slot(uint32_t index) {
    InitOnceExecuteOnce(&g_mfplat_init_once, init_real_mfplat_once, nullptr, nullptr);
    if (index < kMfplatExportCount) {
        FARPROC p = g_mfplat_procs[index];
        if (p) {
            return p;
        }
    }
    return reinterpret_cast<FARPROC>(&mfplat_missing_export_stub);
}

HRESULT STDAPICALLTYPE nax_MFCreateMFByteStreamOnStream(IStream* pStream, IMFByteStream** ppByteStream) {
    InitOnceExecuteOnce(&g_mfplat_init_once, init_real_mfplat_once, nullptr, nullptr);
    const auto real_fn = g_real_create_bs_on_stream.load(std::memory_order_acquire);
    if (!real_fn) {
        if (ppByteStream) {
            *ppByteStream = nullptr;
        }
        return E_NOTIMPL;
    }
    if (!ppByteStream) {
        return real_fn(pStream, nullptr);
    }

    IMFByteStream* real_bs = nullptr;
    const HRESULT hr = real_fn(pStream, &real_bs);
    if (FAILED(hr) || !real_bs) {
        *ppByteStream = real_bs;
        return hr;
    }

    if (should_replace_startup_video_now()) {
        auto* wrapper = new (std::nothrow) NaxStartupByteStreamProxy(real_bs);
        if (wrapper) {
            real_bs->Release();
            *ppByteStream = wrapper;
            return hr;
        }
    }

    *ppByteStream = real_bs;
    return hr;
}

void __cdecl NaxMfPlat_SetStartupSkip(int enabled) {
    std::lock_guard<std::mutex> lk(g_policy_mu);
    g_explicit_override = true;
    g_startup_skip_enabled.store(enabled != 0, std::memory_order_release);
}

void __cdecl NaxMfPlat_GetSkipStats(
    uint32_t* out_count,
    uint64_t* out_saved_bytes,
    uint32_t* out_sizes_buf,
    uint32_t max_sizes) {
    if (out_count) {
        *out_count = g_skipped_count.load(std::memory_order_acquire);
    }
    if (out_saved_bytes) {
        *out_saved_bytes = g_saved_bytes.load(std::memory_order_acquire);
    }
    if (out_sizes_buf && max_sizes > 0) {
        std::lock_guard<std::mutex> lk(g_stats_mu);
        const uint32_t n = std::min<uint32_t>(g_skipped_sizes_count, max_sizes);
        for (uint32_t i = 0; i < n; ++i) {
            out_sizes_buf[i] = g_skipped_sizes[i];
        }
        for (uint32_t i = n; i < max_sizes; ++i) {
            out_sizes_buf[i] = 0;
        }
    }
}

} // extern "C"

BOOL APIENTRY DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self_module = mod;
        g_attach_tick_ms = GetTickCount64();
        DisableThreadLibraryCalls(mod);
    }
    return TRUE;
}
