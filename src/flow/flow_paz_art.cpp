#include "flow_paz_art.h"

#include <windows.h>
#include <wincodec.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace nax::flow {

namespace {

constexpr uint32_t kMaxPazCount = 4096u;
constexpr uint32_t kMaxArtDimension = 2048u;
constexpr uint32_t kMaxArtReadBytes = 8u * 1024u * 1024u; // 8 MiB safety cap per UI image.

uint32_t read_u32_le(const uint8_t* p) noexcept {
    uint32_t v = 0;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

uint16_t read_u16_le(const uint8_t* p) noexcept {
    uint16_t v = 0;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return s;
}

bool read_varint(const uint8_t* buf, size_t size, size_t& pos, uint32_t& out_val) noexcept {
    uint32_t val = 0;
    unsigned shift = 0;
    while (pos < size && shift < 32u) {
        const uint8_t b = buf[pos++];
        val |= static_cast<uint32_t>(b & 0x7Fu) << shift;
        if ((b & 0x80u) == 0u) {
            out_val = val;
            return true;
        }
        shift += 7u;
    }
    return false;
}

bool decode_pamt_trie(
    const uint8_t* buf,
    size_t size,
    std::unordered_map<uint32_t, std::string>& out_nodes) {
    out_nodes.clear();
    size_t pos = 0;
    while (pos < size) {
        const uint32_t start = static_cast<uint32_t>(pos);
        uint32_t delta = 0;
        uint32_t slen = 0;
        if (!read_varint(buf, size, pos, delta) || !read_varint(buf, size, pos, slen)) {
            return false;
        }
        if (slen > size - pos || slen > 4096u) {
            return false;
        }
        std::string piece(reinterpret_cast<const char*>(buf + pos), slen);
        pos += slen;

        if (delta == 0u) {
            out_nodes.emplace(start, std::move(piece));
        } else {
            if (delta > start) {
                return false;
            }
            const auto it = out_nodes.find(start - delta);
            if (it == out_nodes.end()) {
                return false;
            }
            std::string full;
            full.reserve(it->second.size() + piece.size());
            full.append(it->second);
            full.append(piece);
            if (full.size() > 4096u) {
                return false;
            }
            out_nodes.emplace(start, std::move(full));
        }
    }
    return true;
}

void rgb565_to_rgb888(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) noexcept {
    const uint8_t r5 = static_cast<uint8_t>((c >> 11) & 0x1Fu);
    const uint8_t g6 = static_cast<uint8_t>((c >> 5) & 0x3Fu);
    const uint8_t b5 = static_cast<uint8_t>(c & 0x1Fu);
    r = static_cast<uint8_t>((r5 << 3) | (r5 >> 2));
    g = static_cast<uint8_t>((g6 << 2) | (g6 >> 4));
    b = static_cast<uint8_t>((b5 << 3) | (b5 >> 2));
}

void decode_bc1_block(
    const uint8_t* blk,
    uint8_t* dst_bgra,
    uint32_t img_w,
    uint32_t bx,
    uint32_t by,
    bool force_opaque) noexcept {
    const uint16_t c0 = read_u16_le(blk);
    const uint16_t c1 = read_u16_le(blk + 2);
    const uint32_t indices = read_u32_le(blk + 4);

    uint8_t pal[4][4]{};
    rgb565_to_rgb888(c0, pal[0][2], pal[0][1], pal[0][0]);
    pal[0][3] = 255u;
    rgb565_to_rgb888(c1, pal[1][2], pal[1][1], pal[1][0]);
    pal[1][3] = 255u;

    if (force_opaque || c0 > c1) {
        for (int ch = 0; ch < 3; ++ch) {
            pal[2][ch] = static_cast<uint8_t>((2u * pal[0][ch] + pal[1][ch] + 1u) / 3u);
            pal[3][ch] = static_cast<uint8_t>((pal[0][ch] + 2u * pal[1][ch] + 1u) / 3u);
        }
        pal[2][3] = 255u;
        pal[3][3] = 255u;
    } else {
        for (int ch = 0; ch < 3; ++ch) {
            pal[2][ch] = static_cast<uint8_t>((pal[0][ch] + pal[1][ch]) / 2u);
            pal[3][ch] = 0u;
        }
        pal[2][3] = 255u;
        pal[3][3] = 0u;
    }

    for (uint32_t py = 0; py < 4u; ++py) {
        uint8_t* row = dst_bgra + (static_cast<size_t>(by + py) * img_w + bx) * 4u;
        for (uint32_t px = 0; px < 4u; ++px) {
            const uint32_t idx = (indices >> ((py * 4u + px) * 2u)) & 0x3u;
            row[px * 4u + 0] = pal[idx][0];
            row[px * 4u + 1] = pal[idx][1];
            row[px * 4u + 2] = pal[idx][2];
            row[px * 4u + 3] = force_opaque ? 255u : pal[idx][3];
        }
    }
}

void decode_bc3_block(
    const uint8_t* blk,
    uint8_t* dst_bgra,
    uint32_t img_w,
    uint32_t bx,
    uint32_t by) noexcept {
    // First 8 bytes: BC4 alpha block.
    uint8_t alphas[8]{};
    alphas[0] = blk[0];
    alphas[1] = blk[1];
    if (alphas[0] > alphas[1]) {
        for (int i = 1; i <= 6; ++i) {
            alphas[i + 1] = static_cast<uint8_t>(((7 - i) * alphas[0] + i * alphas[1] + 3) / 7);
        }
    } else {
        for (int i = 1; i <= 4; ++i) {
            alphas[i + 1] = static_cast<uint8_t>(((5 - i) * alphas[0] + i * alphas[1] + 2) / 5);
        }
        alphas[6] = 0u;
        alphas[7] = 255u;
    }

    uint64_t alpha_bits = 0;
    for (int i = 0; i < 6; ++i) {
        alpha_bits |= static_cast<uint64_t>(blk[2 + i]) << (i * 8);
    }

    // Next 8 bytes: 4-color BC1 color block.
    decode_bc1_block(blk + 8, dst_bgra, img_w, bx, by, true);

    for (uint32_t py = 0; py < 4u; ++py) {
        uint8_t* row = dst_bgra + (static_cast<size_t>(by + py) * img_w + bx) * 4u;
        for (uint32_t px = 0; px < 4u; ++px) {
            const uint32_t aidx = static_cast<uint32_t>((alpha_bits >> ((py * 4u + px) * 3u)) & 0x7u);
            row[px * 4u + 3] = alphas[aidx];
        }
    }
}

bool read_entire_file_bounded(const std::wstring& path, size_t max_bytes, std::vector<uint8_t>& out) {
    out.clear();
    HANDLE fh = CreateFileW(
        path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (fh == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER fsz{};
    if (!GetFileSizeEx(fh, &fsz) || fsz.QuadPart <= 0 || static_cast<uint64_t>(fsz.QuadPart) > max_bytes) {
        CloseHandle(fh);
        return false;
    }
    out.resize(static_cast<size_t>(fsz.QuadPart));
    size_t total = 0;
    while (total < out.size()) {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(out.size() - total, 4u * 1024u * 1024u));
        DWORD got = 0;
        if (!ReadFile(fh, out.data() + total, chunk, &got, nullptr) || got == 0) {
            CloseHandle(fh);
            out.clear();
            return false;
        }
        total += got;
    }
    CloseHandle(fh);
    return true;
}

bool read_file_slice(const std::wstring& path, uint32_t offset, uint32_t length, std::vector<uint8_t>& out) {
    out.clear();
    if (length == 0u || length > kMaxArtReadBytes) {
        return false;
    }
    HANDLE fh = CreateFileW(
        path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (fh == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER pos{};
    pos.QuadPart = static_cast<LONGLONG>(offset);
    if (!SetFilePointerEx(fh, pos, nullptr, FILE_BEGIN)) {
        CloseHandle(fh);
        return false;
    }
    out.resize(length);
    size_t total = 0;
    while (total < length) {
        DWORD got = 0;
        if (!ReadFile(fh, out.data() + total, static_cast<DWORD>(length - total), &got, nullptr) || got == 0) {
            CloseHandle(fh);
            out.clear();
            return false;
        }
        total += got;
    }
    CloseHandle(fh);
    return true;
}

} // namespace

bool parse_pamt_art_entries(
    const uint8_t* data,
    size_t size,
    const std::wstring& paz_dir,
    std::unordered_map<std::string, PazArtEntry>& out_map) {
    if (!data || size < 24u) {
        return false;
    }
    size_t pos = 0;
    const uint32_t paz_cnt = read_u32_le(data + 4);
    pos = 12u;
    if (paz_cnt > kMaxPazCount || static_cast<size_t>(paz_cnt) * 12u > size - pos) {
        return false;
    }
    pos += static_cast<size_t>(paz_cnt) * 12u;

    if (4u > size - pos) {
        return false;
    }
    const uint32_t flen = read_u32_le(data + pos);
    pos += 4u;
    if (flen > size - pos) {
        return false;
    }
    std::unordered_map<uint32_t, std::string> fnodes;
    if (!decode_pamt_trie(data + pos, flen, fnodes)) {
        return false;
    }
    pos += flen;

    if (4u > size - pos) {
        return false;
    }
    const uint32_t nlen = read_u32_le(data + pos);
    pos += 4u;
    if (nlen > size - pos) {
        return false;
    }
    const uint8_t* nblob = data + pos;
    pos += nlen;

    if (4u > size - pos) {
        return false;
    }
    const uint32_t fcnt = read_u32_le(data + pos);
    pos += 4u;
    if (static_cast<size_t>(fcnt) * 16u > size - pos) {
        return false;
    }

    struct TargetRange {
        uint32_t first_file = 0;
        uint32_t count = 0;
        bool is_png = false;
    };
    std::vector<TargetRange> target_ranges;
    for (uint32_t i = 0; i < fcnt; ++i) {
        const uint32_t foff = read_u32_le(data + pos + 4);
        const uint32_t first_f = read_u32_le(data + pos + 8);
        const uint32_t cnt = read_u32_le(data + pos + 12);
        pos += 16u;

        const auto fit = fnodes.find(foff);
        if (fit == fnodes.end() || cnt == 0u) {
            continue;
        }
        const std::string lower_folder = to_lower_ascii(fit->second);
        if (lower_folder == "ui/texture/image/knowledgeimage") {
            target_ranges.push_back({first_f, cnt, false});
        } else if (lower_folder == "ui/splashscreen") {
            target_ranges.push_back({first_f, cnt, true});
        }
    }

    if (target_ranges.empty()) {
        return true;
    }

    if (4u > size - pos) {
        return false;
    }
    const uint32_t file_cnt = read_u32_le(data + pos);
    pos += 4u;
    if (static_cast<size_t>(file_cnt) * 20u > size - pos) {
        return false;
    }

    std::unordered_map<uint32_t, std::string> nnodes;
    if (!decode_pamt_trie(nblob, nlen, nnodes)) {
        return false;
    }

    for (const TargetRange& tr : target_ranges) {
        if (tr.first_file > file_cnt || tr.count > file_cnt - tr.first_file) {
            return false;
        }
        for (uint32_t i = 0; i < tr.count; ++i) {
            const uint32_t idx = tr.first_file + i;
            const uint8_t* rec = data + pos + static_cast<size_t>(idx) * 20u;
            const uint32_t name_off = read_u32_le(rec + 0);
            const uint32_t paz_off = read_u32_le(rec + 4);
            const uint32_t comp_sz = read_u32_le(rec + 8);
            const uint32_t orig_sz = read_u32_le(rec + 12);
            const uint32_t u4 = read_u32_le(rec + 16);
            const uint32_t paz_idx = u4 & 0xFFFFu;

            if (comp_sz == 0u || orig_sz == 0u || comp_sz > kMaxArtReadBytes || orig_sz > kMaxArtReadBytes) {
                continue;
            }
            // Only index opaque 512x512 DXT1 scenic cards (131,200 bytes) from knowledgeimage;
            // skip 262,272-byte DXT5 transparent map icons and 1 MB UI glyphs so every card is full-bleed artwork.
            if (!tr.is_png && orig_sz != 131200u) {
                continue;
            }
            const auto nit = nnodes.find(name_off);
            if (nit == nnodes.end() || nit->second.empty()) {
                continue;
            }

            std::string key = to_lower_ascii(nit->second);
            PazArtEntry entry{};
            entry.paz_path = paz_dir;
            if (!entry.paz_path.empty() && entry.paz_path.back() != L'\\' && entry.paz_path.back() != L'/') {
                entry.paz_path.push_back(L'\\');
            }
            entry.paz_path += std::to_wstring(paz_idx) + L".paz";
            entry.offset = paz_off;
            entry.comp_size = comp_sz;
            entry.orig_size = orig_sz;
            entry.is_png = tr.is_png;
            out_map[std::move(key)] = std::move(entry);
        }
    }

    return true;
}

bool lz4_decompress_block(
    const uint8_t* src,
    size_t src_len,
    uint8_t* dst,
    size_t dst_cap,
    size_t& out_written) noexcept {
    out_written = 0;
    if (!src || !dst) {
        return false;
    }
    size_t si = 0;
    size_t di = 0;
    while (si < src_len) {
        const uint8_t token = src[si++];
        size_t lit_len = static_cast<size_t>(token >> 4);
        if (lit_len == 15u) {
            bool terminated = false;
            while (si < src_len) {
                const uint8_t extra = src[si++];
                lit_len += extra;
                if (extra != 255u) {
                    terminated = true;
                    break;
                }
            }
            if (!terminated) {
                return false;
            }
        }
        if (lit_len > src_len - si || lit_len > dst_cap - di) {
            return false;
        }
        if (lit_len > 0u) {
            std::memcpy(dst + di, src + si, lit_len);
            si += lit_len;
            di += lit_len;
        }
        if (si >= src_len) {
            break;
        }
        if (src_len - si < 2u) {
            return false;
        }
        const uint16_t off = static_cast<uint16_t>(src[si] | (static_cast<uint16_t>(src[si + 1]) << 8));
        si += 2u;
        if (off == 0u || off > di) {
            return false;
        }
        size_t match_len = static_cast<size_t>(token & 0x0Fu) + 4u;
        if ((token & 0x0Fu) == 15u) {
            bool terminated = false;
            while (si < src_len) {
                const uint8_t extra = src[si++];
                match_len += extra;
                if (extra != 255u) {
                    terminated = true;
                    break;
                }
            }
            if (!terminated) {
                return false;
            }
        }
        if (match_len > dst_cap - di) {
            return false;
        }
        size_t match_pos = di - off;
        for (size_t k = 0; k < match_len; ++k) {
            dst[di++] = dst[match_pos++];
        }
    }
    out_written = di;
    return true;
}

bool decode_dds_bgra(
    const uint8_t* dds_bytes,
    size_t dds_size,
    uint32_t orig_size,
    DecodedArtImage& out_img) {
    out_img = DecodedArtImage{};
    if (!dds_bytes || dds_size < 128u || std::memcmp(dds_bytes, "DDS ", 4) != 0) {
        return false;
    }
    const uint32_t hdr_size = read_u32_le(dds_bytes + 4);
    const uint32_t height = read_u32_le(dds_bytes + 12);
    const uint32_t width = read_u32_le(dds_bytes + 16);
    if (hdr_size != 124u ||
        width < 4u || height < 4u ||
        width > kMaxArtDimension || height > kMaxArtDimension ||
        (width % 4u) != 0u || (height % 4u) != 0u) {
        return false;
    }

    const bool is_dxt1 = (std::memcmp(dds_bytes + 84, "DXT1", 4) == 0);
    const bool is_dxt5 = (std::memcmp(dds_bytes + 84, "DXT5", 4) == 0);
    if (!is_dxt1 && !is_dxt5) {
        return false;
    }

    const size_t blocks_x = width / 4u;
    const size_t blocks_y = height / 4u;
    const size_t block_bytes = is_dxt1 ? 8u : 16u;
    const size_t expected_payload = blocks_x * blocks_y * block_bytes;

    const uint8_t* payload = nullptr;
    std::vector<uint8_t> decompressed;
    if (dds_size < orig_size && orig_size > 128u) {
        const size_t expected_orig_payload = static_cast<size_t>(orig_size) - 128u;
        if (expected_orig_payload < expected_payload || expected_orig_payload > kMaxArtReadBytes) {
            return false;
        }
        decompressed.resize(expected_orig_payload);
        size_t written = 0;
        if (!lz4_decompress_block(dds_bytes + 128u, dds_size - 128u, decompressed.data(), decompressed.size(), written) ||
            written < expected_payload) {
            return false;
        }
        payload = decompressed.data();
    } else {
        if (dds_size - 128u < expected_payload) {
            return false;
        }
        payload = dds_bytes + 128u;
    }

    out_img.width = width;
    out_img.height = height;
    out_img.bgra.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);

    size_t boff = 0;
    for (uint32_t by = 0; by < height; by += 4u) {
        for (uint32_t bx = 0; bx < width; bx += 4u) {
            if (is_dxt1) {
                decode_bc1_block(payload + boff, out_img.bgra.data(), width, bx, by, false);
            } else {
                decode_bc3_block(payload + boff, out_img.bgra.data(), width, bx, by);
            }
            boff += block_bytes;
        }
    }
    return true;
}

bool decode_png_bgra(
    const uint8_t* png_bytes,
    size_t png_size,
    DecodedArtImage& out_img) {
    out_img = DecodedArtImage{};
    if (!png_bytes || png_size < 8u || png_size > kMaxArtReadBytes) {
        return false;
    }
    static constexpr uint8_t kPngSig[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    if (std::memcmp(png_bytes, kPngSig, 8) != 0) {
        return false;
    }

    const HRESULT co_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool need_uninit = SUCCEEDED(co_hr);

    bool ok = false;
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;

    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        factory &&
        SUCCEEDED(factory->CreateStream(&stream)) && stream &&
        SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(png_bytes), static_cast<DWORD>(png_size))) &&
        SUCCEEDED(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) && decoder &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) && frame &&
        SUCCEEDED(factory->CreateFormatConverter(&converter)) && converter &&
        SUCCEEDED(converter->Initialize(
            frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        UINT w = 0;
        UINT h = 0;
        if (SUCCEEDED(converter->GetSize(&w, &h)) &&
            w >= 4u && h >= 4u && w <= kMaxArtDimension && h <= kMaxArtDimension) {
            out_img.width = w;
            out_img.height = h;
            out_img.bgra.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
            const UINT stride = w * 4u;
            if (SUCCEEDED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(out_img.bgra.size()), out_img.bgra.data()))) {
                ok = true;
            } else {
                out_img = DecodedArtImage{};
            }
        }
    }

    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (stream) stream->Release();
    if (factory) factory->Release();
    if (need_uninit) {
        CoUninitialize();
    }
    return ok;
}

size_t PazArtArchive::index_from_game_root(const std::wstring& game_root_dir) {
    if (game_root_dir.empty()) {
        return 0;
    }
    std::wstring base = game_root_dir;
    if (base.back() != L'\\' && base.back() != L'/') {
        base.push_back(L'\\');
    }

    std::unordered_map<std::string, PazArtEntry> parsed;
    parsed.reserve(6000);

    const std::wstring dirs[2] = {
        base + L"0012",
        base + L"dlc\\dlc_01\\0012",
    };

    for (const std::wstring& dir : dirs) {
        std::vector<uint8_t> buf;
        if (read_entire_file_bounded(dir + L"\\0.pamt", 32u * 1024u * 1024u, buf)) {
            parse_pamt_art_entries(buf.data(), buf.size(), dir, parsed);
        }
    }

    std::lock_guard<std::mutex> lk(mu_);
    entries_ = std::move(parsed);
    indexed_ = true;
    return entries_.size();
}

bool PazArtArchive::is_indexed() const noexcept {
    std::lock_guard<std::mutex> lk(mu_);
    return indexed_;
}

size_t PazArtArchive::entry_count() const noexcept {
    std::lock_guard<std::mutex> lk(mu_);
    return entries_.size();
}

bool PazArtArchive::has_art(const std::string& lower_key) const {
    std::lock_guard<std::mutex> lk(mu_);
    return entries_.find(lower_key) != entries_.end();
}

bool PazArtArchive::load_art_cached(const std::string& lower_key, DecodedArtImage& out_img) {
    out_img = DecodedArtImage{};
    PazArtEntry entry{};
    {
        std::lock_guard<std::mutex> lk(mu_);
        const auto cit = lru_map_.find(lower_key);
        if (cit != lru_map_.end()) {
            lru_.splice(lru_.begin(), lru_, cit->second);
            out_img = cit->second->img;
            return true;
        }
        const auto eit = entries_.find(lower_key);
        if (eit == entries_.end()) {
            return false;
        }
        entry = eit->second;
    }

    std::vector<uint8_t> raw;
    if (!read_file_slice(entry.paz_path, entry.offset, entry.comp_size, raw)) {
        return false;
    }

    DecodedArtImage decoded{};
    const bool ok = entry.is_png
        ? decode_png_bgra(raw.data(), raw.size(), decoded)
        : decode_dds_bgra(raw.data(), raw.size(), entry.orig_size, decoded);
    if (!ok || !decoded.valid()) {
        return false;
    }

    {
        std::lock_guard<std::mutex> lk(mu_);
        const auto cit = lru_map_.find(lower_key);
        if (cit != lru_map_.end()) {
            lru_.splice(lru_.begin(), lru_, cit->second);
            cit->second->img = decoded;
        } else {
            if (lru_.size() >= kMaxCachedImages) {
                lru_map_.erase(lru_.back().key);
                lru_.pop_back();
            }
            lru_.push_front(CacheItem{lower_key, decoded});
            lru_map_[lower_key] = lru_.begin();
        }
    }

    out_img = std::move(decoded);
    return true;
}

void PazArtArchive::clear_cache() {
    std::lock_guard<std::mutex> lk(mu_);
    lru_map_.clear();
    lru_.clear();
}

} // namespace nax::flow
