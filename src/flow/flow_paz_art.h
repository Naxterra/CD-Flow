#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace nax::flow {

struct PazArtEntry {
    std::wstring paz_path;
    uint32_t offset = 0;
    uint32_t comp_size = 0;
    uint32_t orig_size = 0;
    bool is_png = false;
};

struct DecodedArtImage {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> bgra; // Top-down 32-bit BGRA (width * height * 4 bytes).

    bool valid() const noexcept {
        return width > 0 && height > 0 &&
               bgra.size() == static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    }
};

// Parse a Pearl Abyss .pamt manifest buffer and append entries from ui/texture/image/knowledgeimage
// and ui/splashscreen into out_map (keyed by lowercase asset name without extension).
bool parse_pamt_art_entries(
    const uint8_t* data,
    size_t size,
    const std::wstring& paz_dir,
    std::unordered_map<std::string, PazArtEntry>& out_map);

// Bounds-checked LZ4 raw block decompressor used for compressed DDS payloads in .paz archives.
bool lz4_decompress_block(
    const uint8_t* src,
    size_t src_len,
    uint8_t* dst,
    size_t dst_cap,
    size_t& out_written) noexcept;

// Decode an uncompressed or LZ4-compressed DXT1/DXT5 DDS buffer into a top-down 32-bit BGRA image.
bool decode_dds_bgra(
    const uint8_t* dds_bytes,
    size_t dds_size,
    uint32_t orig_size,
    DecodedArtImage& out_img);

// Decode a PNG buffer (e.g. ui/splashscreen/splashscreen_0) into a top-down 32-bit BGRA image via WIC.
bool decode_png_bgra(
    const uint8_t* png_bytes,
    size_t png_size,
    DecodedArtImage& out_img);

// Lightweight, thread-safe runtime artwork index and bounded LRU bitmap cache backed by local .paz archives.
class PazArtArchive {
public:
    static constexpr size_t kMaxCachedImages = 8;

    // Index 0012\0.pamt (and optional dlc\dlc_01\0012\0.pamt) from the game's root directory.
    // Safe to call once on a low-priority background thread.
    size_t index_from_game_root(const std::wstring& game_root_dir);

    bool is_indexed() const noexcept;
    size_t entry_count() const noexcept;
    bool has_art(const std::string& lower_key) const;

    // Load and decode the requested lowercase art key (using LRU cache if already decoded).
    // Returns false cleanly if the key is missing or fails validation.
    bool load_art_cached(const std::string& lower_key, DecodedArtImage& out_img);

    void clear_cache();

private:
    struct CacheItem {
        std::string key;
        DecodedArtImage img;
    };

    mutable std::mutex mu_;
    bool indexed_ = false;
    std::unordered_map<std::string, PazArtEntry> entries_;
    std::list<CacheItem> lru_;
    std::unordered_map<std::string, std::list<CacheItem>::iterator> lru_map_;
};

} // namespace nax::flow
