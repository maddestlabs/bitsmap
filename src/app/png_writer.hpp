#pragma once

#include "bitsmap.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace bitsmap_app {

// Minimal, zero-dependency, standards-compliant RGBA8 PNG encoder.
// Uses uncompressed DEFLATE stored blocks (fast, exact, works in native & WASM).
inline std::vector<uint8_t> encode_png_rgba(const uint8_t* rgba, int width, int height) {
    std::vector<uint8_t> out;
    if (!rgba || width <= 0 || height <= 0) return out;

    auto push_be32 = [&](std::vector<uint8_t>& dst, uint32_t v) {
        dst.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
        dst.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        dst.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        dst.push_back(static_cast<uint8_t>(v & 0xFF));
    };

    auto crc32 = [](const uint8_t* data, size_t len) -> uint32_t {
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) {
            c ^= data[i];
            for (int b = 0; b < 8; ++b) {
                c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
        }
        return c ^ 0xFFFFFFFFu;
    };

    auto push_chunk = [&](const char type[4], const std::vector<uint8_t>& payload) {
        push_be32(out, static_cast<uint32_t>(payload.size()));
        size_t start = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), payload.begin(), payload.end());
        uint32_t crc = crc32(out.data() + start, out.size() - start);
        push_be32(out, crc);
    };

    // PNG signature
    static constexpr uint8_t kSig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    out.insert(out.end(), kSig, kSig + 8);

    // IHDR
    std::vector<uint8_t> ihdr;
    ihdr.reserve(13);
    push_be32(ihdr, static_cast<uint32_t>(width));
    push_be32(ihdr, static_cast<uint32_t>(height));
    ihdr.push_back(8); // bit depth
    ihdr.push_back(6); // color type: RGBA
    ihdr.push_back(0); // compression
    ihdr.push_back(0); // filter
    ihdr.push_back(0); // interlace
    push_chunk("IHDR", ihdr);

    // Raw scanlines (filter byte 0 + RGBA row)
    const size_t row_bytes = static_cast<size_t>(width) * 4;
    const size_t raw_size = (row_bytes + 1) * static_cast<size_t>(height);
    std::vector<uint8_t> raw;
    raw.reserve(raw_size);
    for (int y = 0; y < height; ++y) {
        raw.push_back(0); // Filter type: None
        const uint8_t* row = rgba + static_cast<size_t>(y) * row_bytes;
        raw.insert(raw.end(), row, row + row_bytes);
    }

    // Zlib stream with stored DEFLATE blocks (max 65535 bytes per block)
    std::vector<uint8_t> idat;
    idat.reserve(raw.size() + (raw.size() / 65535 + 1) * 5 + 6);
    idat.push_back(0x78); // CMF: deflate, 32K window
    idat.push_back(0x01); // FLG: no dict, check bits

    uint32_t s1 = 1, s2 = 0;
    size_t offset = 0;
    while (offset < raw.size()) {
        size_t chunk = std::min<size_t>(65535, raw.size() - offset);
        uint8_t bfinal = (offset + chunk >= raw.size()) ? 1 : 0;
        uint16_t len16 = static_cast<uint16_t>(chunk);
        uint16_t nlen16 = static_cast<uint16_t>(~len16);

        idat.push_back(bfinal); // BTYPE = 00 (stored)
        idat.push_back(static_cast<uint8_t>(len16 & 0xFF));
        idat.push_back(static_cast<uint8_t>((len16 >> 8) & 0xFF));
        idat.push_back(static_cast<uint8_t>(nlen16 & 0xFF));
        idat.push_back(static_cast<uint8_t>((nlen16 >> 8) & 0xFF));

        const uint8_t* ptr = raw.data() + offset;
        idat.insert(idat.end(), ptr, ptr + chunk);
        for (size_t i = 0; i < chunk; ++i) {
            s1 = (s1 + ptr[i]) % 65521u;
            s2 = (s2 + s1) % 65521u;
        }
        offset += chunk;
    }

    push_be32(idat, (s2 << 16) | s1); // Adler-32
    push_chunk("IDAT", idat);

    // IEND
    push_chunk("IEND", {});
    return out;
}

// True 8-bit indexed-color PNG (PLTE + optional tRNS for transparency).
// Produces ~4x smaller files and preserves the exact retro color table for Aseprite/GIMP/Tiled.
inline std::vector<uint8_t> encode_png_indexed(const uint8_t* indexed,
                                               const uint8_t* rgba_for_alpha,
                                               int grid_w,
                                               int grid_h,
                                               const std::vector<bitsmap::ColorRGBA>& palette,
                                               int export_scale = 1) {
    std::vector<uint8_t> out;
    if (!indexed || grid_w <= 0 || grid_h <= 0 || palette.empty()) return out;

    const int scale = (export_scale > 1) ? export_scale : 1;
    const int width = grid_w * scale;
    const int height = grid_h * scale;
    const size_t n_grid = static_cast<size_t>(grid_w) * static_cast<size_t>(grid_h);

    // Detect if any pixel is transparent
    bool has_alpha = false;
    if (rgba_for_alpha) {
        for (size_t i = 0; i < n_grid; ++i) {
            if (rgba_for_alpha[i * 4 + 3] == 0) {
                has_alpha = true;
                break;
            }
        }
    }

    auto push_be32 = [](std::vector<uint8_t>& dst, uint32_t v) {
        dst.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
        dst.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        dst.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        dst.push_back(static_cast<uint8_t>(v & 0xFF));
    };

    auto crc32 = [](const uint8_t* data, size_t len) -> uint32_t {
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) {
            c ^= data[i];
            for (int b = 0; b < 8; ++b) {
                c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
        }
        return c ^ 0xFFFFFFFFu;
    };

    auto push_chunk = [&](const char type[4], const std::vector<uint8_t>& payload) {
        push_be32(out, static_cast<uint32_t>(payload.size()));
        size_t start = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), payload.begin(), payload.end());
        uint32_t crc = crc32(out.data() + start, out.size() - start);
        push_be32(out, crc);
    };

    static constexpr uint8_t kSig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    out.insert(out.end(), kSig, kSig + 8);

    // IHDR (color type 3 = indexed palette, 8-bit depth)
    std::vector<uint8_t> ihdr;
    ihdr.reserve(13);
    push_be32(ihdr, static_cast<uint32_t>(width));
    push_be32(ihdr, static_cast<uint32_t>(height));
    ihdr.push_back(8); // bit depth
    ihdr.push_back(3); // color type: Indexed
    ihdr.push_back(0); // compression
    ihdr.push_back(0); // filter
    ihdr.push_back(0); // interlace
    push_chunk("IHDR", ihdr);

    // PLTE (+ tRNS if transparent pixels exist; slot 0 becomes transparent)
    const size_t max_opaque = has_alpha ? 255u : 256u;
    const size_t pal_count = std::min(palette.size(), max_opaque);
    std::vector<uint8_t> plte;
    plte.reserve((pal_count + (has_alpha ? 1u : 0u)) * 3u);
    if (has_alpha) {
        plte.push_back(0); plte.push_back(0); plte.push_back(0);
    }
    for (size_t i = 0; i < pal_count; ++i) {
        plte.push_back(palette[i].r);
        plte.push_back(palette[i].g);
        plte.push_back(palette[i].b);
    }
    push_chunk("PLTE", plte);

    if (has_alpha) {
        std::vector<uint8_t> trns = { 0 }; // index 0 = alpha 0, all others implicitly 255
        push_chunk("tRNS", trns);
    }

    // Raw indexed scanlines (filter byte 0 + 1 byte per pixel)
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(height) * (static_cast<size_t>(width) + 1u));
    for (int y = 0; y < height; ++y) {
        raw.push_back(0);
        const int gy = y / scale;
        for (int x = 0; x < width; ++x) {
            const int gx = x / scale;
            const size_t gidx = static_cast<size_t>(gy) * static_cast<size_t>(grid_w) + static_cast<size_t>(gx);
            if (has_alpha && rgba_for_alpha && rgba_for_alpha[gidx * 4 + 3] == 0) {
                raw.push_back(0);
            } else {
                uint8_t idx = indexed[gidx];
                if (idx >= pal_count) idx = static_cast<uint8_t>(pal_count - 1);
                raw.push_back(has_alpha ? static_cast<uint8_t>(idx + 1) : idx);
            }
        }
    }

    // Zlib stored DEFLATE blocks
    std::vector<uint8_t> idat;
    idat.reserve(raw.size() + (raw.size() / 65535 + 1) * 5 + 6);
    idat.push_back(0x78);
    idat.push_back(0x01);

    uint32_t s1 = 1, s2 = 0;
    size_t offset = 0;
    while (offset < raw.size()) {
        size_t chunk = std::min<size_t>(65535, raw.size() - offset);
        uint8_t bfinal = (offset + chunk >= raw.size()) ? 1 : 0;
        uint16_t len16 = static_cast<uint16_t>(chunk);
        uint16_t nlen16 = static_cast<uint16_t>(~len16);

        idat.push_back(bfinal);
        idat.push_back(static_cast<uint8_t>(len16 & 0xFF));
        idat.push_back(static_cast<uint8_t>((len16 >> 8) & 0xFF));
        idat.push_back(static_cast<uint8_t>(nlen16 & 0xFF));
        idat.push_back(static_cast<uint8_t>((nlen16 >> 8) & 0xFF));

        const uint8_t* ptr = raw.data() + offset;
        idat.insert(idat.end(), ptr, ptr + chunk);
        for (size_t i = 0; i < chunk; ++i) {
            s1 = (s1 + ptr[i]) % 65521u;
            s2 = (s2 + s1) % 65521u;
        }
        offset += chunk;
    }

    push_be32(idat, (s2 << 16) | s1);
    push_chunk("IDAT", idat);
    push_chunk("IEND", {});
    return out;
}

} // namespace bitsmap_app
