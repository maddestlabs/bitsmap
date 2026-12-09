// Bitsmap v0.1.0 — Single-File Header (Zero Dependencies)
// Generated automatically by tools/amalgamate.py — DO NOT EDIT DIRECTLY.
//
// Usage:
//   In ONE .cpp file:
//     #define BITSMAP_IMPLEMENTATION
//     #include "bitsmap.hpp"
//   In all other files:
//     #include "bitsmap.hpp"
//
//   Zero external dependencies. Requires C++20.

#ifndef BITSMAP_HPP_INCLUDED
#define BITSMAP_HPP_INCLUDED

// --- include/bitsmap/types.hpp ---
#include <cstdint>
#include <string>
#include <vector>

namespace bitsmap {

struct ColorRGBA {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    bool operator==(const ColorRGBA& o) const = default;
};

struct ImageRGBA {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels; // width * height * 4 (RGBA8)

    bool empty() const {
        return width <= 0 || height <= 0 ||
               pixels.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    }
};

enum class SourceMode : uint8_t {
    Image = 0,          // Convert an input RGBA raster
    LinearGradient,     // Procedural linear gradient (Dither Machine style)
    RadialGradient      // Procedural radial gradient
};

enum class SamplingMode : uint8_t {
    Nearest = 0,        // Point sampling with optional X/Y sub-pixel offset
    BoxArea,            // Crisp area/box average downsampling
    ClusterMode,        // Dominant color per block (preserves hard sprite edges)
    AutoGridSnap        // Edge-profile lattice detection & snapping (fixes AI mixels)
};

enum class PaletteMode : uint8_t {
    AutoOklab = 0,      // Perceptual Oklab K-means++ quantization
    AutoMedianCut,      // Fast classic Median-Cut quantization
    Builtin,            // Built-in retro hardware / Lospec-style palette
    Custom              // User-supplied locked palette
};

enum class BuiltinPalette : uint8_t {
    GameBoy = 0,        // 4 colors (DMG green)
    GameBoyPocket,      // 4 colors (warm monochrome)
    OneBit,             // 2 colors (black & white)
    CGA4,               // 4 colors (classic magenta/cyan)
    NES,                // 54 colors
    C64,                // 16 colors (Pepto)
    PICO8,              // 16 colors
    DB16,               // 16 colors (DawnBringer 16)
    Sweetie16,          // 16 colors
    Endesga32,          // 32 colors
    Doom,               // 256 colors (PLAYPAL subset/classic)
    VGA16               // 16 colors (EGA/VGA default)
};

enum class DitherMode : uint8_t {
    None = 0,
    Bayer2x2,
    Bayer4x4,
    Bayer8x8,
    Cluster4x4,
    Cluster8x8,
    BlueNoise,
    FloydSteinberg,
    Atkinson,           // Classic 1-bit Macintosh look (6/8 error diffusion)
    SierraLite,
    Stucki
};

enum class ColorMetric : uint8_t {
    Oklab = 0,          // Perceptually uniform Oklab distance
    Redmean,            // Fast perceptual RGB approximation
    RGB                 // Linear/sRGB Euclidean distance
};

enum class OutlineMode : uint8_t {
    Alpha = 0,          // 1px silhouette outline on transparent pixels adjacent to opaque sprite
    Edge,               // 1px dark outline along strong perceptual (Oklab) edges (opaque scenes + sprites)
    SelOut              // Selective/tinted 1px dark outline (hue-shifted darker palette shade per pixel)
};

enum class ProcessPreset : uint8_t {
    RetroPixel = 0,     // Balanced PixaTool / SLK_img2pixel style
    AiGridSnap,         // Auto-detect grid + snap mixels + Oklab quantize
    GameBoy,            // 4-color DMG palette + Bayer 4x4
    OneBitMac,          // 1-bit monochrome + Atkinson error diffusion
    DitherGradient      // Procedural multi-stop dithered gradient
};

struct AdjustOptions {
    float brightness = 0.0f;    // -1.0 .. +1.0
    float contrast   = 1.0f;    //  0.0 ..  3.0
    float saturation = 1.0f;    //  0.0 ..  3.0
    float gamma      = 1.0f;    //  0.2 ..  3.0
    float hue_shift  = 0.0f;    // -180 .. +180 degrees
    float sharpen    = 0.0f;    //  0.0 ..  2.0 (unsharp mask)
    float edge_darken = 0.0f;   //  0.0 ..  2.0 (dark-only valley/edge emphasis, no bright halos)
    float blur       = 0.0f;    //  0.0 ..  4.0 (Gaussian pre-blur radius)
    uint8_t alpha_threshold = 128; // Pixels below this alpha become fully transparent
};

struct GridSnapOptions {
    bool auto_detect = true;
    int min_cell_size = 2;          // Minimum detected pixel block size
    int max_cell_size = 32;         // Maximum detected pixel block size
    float snap_tolerance = 0.35f;   // Allowed fractional drift when snapping cut lines
    bool trim_border_mixels = true;
};

struct GradientStop {
    ColorRGBA color{};
    float position = 0.0f; // 0.0 .. 1.0
};

struct GradientOptions {
    int width = 128;
    int height = 128;
    float angle_deg = 90.0f;
    std::vector<GradientStop> stops;
};

struct ProcessOptions {
    SourceMode source_mode = SourceMode::Image;
    SamplingMode sampling = SamplingMode::BoxArea;
    PaletteMode palette_mode = PaletteMode::AutoOklab;
    BuiltinPalette builtin_palette = BuiltinPalette::PICO8;
    DitherMode dither = DitherMode::Bayer4x4;
    ColorMetric metric = ColorMetric::Oklab;

    // Resolution control:
    // If target_w > 0 or target_h > 0, downscale to target dimensions (preserving aspect if one is 0).
    // Otherwise, divide input dimensions by pixel_size (ignored when sampling == AutoGridSnap).
    int pixel_size = 4;
    int target_w = 0;
    int target_h = 0;
    float x_offset = 0.0f; // -0.5 .. +0.5 cell sampling nudge
    float y_offset = 0.0f;
    float dark_preserve = 0.0f; // 0.0 .. 1.0 dark/line-aware downsampling bias

    // Palette & dithering
    int max_colors = 16;
    float dither_strength = 0.75f; // 0.0 .. 1.5
    std::vector<ColorRGBA> custom_palette;

    // Optional post-processing
    bool add_outline = false;
    OutlineMode outline_mode = OutlineMode::Edge;
    ColorRGBA outline_color{ 16, 16, 24, 255 };
    float outline_threshold = 0.22f; // 0.05 .. 0.60 Oklab perceptual edge threshold for Edge/SelOut
    int export_scale = 1; // Integer nearest-neighbor upscale factor (1 = native 1x pixel grid)

    AdjustOptions adjust{};
    GridSnapOptions grid_snap{};
    GradientOptions gradient{};
};

struct ProcessResult {
    bool ok = false;
    std::string error;

    ImageRGBA output;                   // Final RGBA8 pixel art (at native grid or export_scale)
    std::vector<ColorRGBA> palette;     // Final resolved palette
    std::vector<uint8_t> indexed;       // 1-byte palette index per pixel (at native grid_w * grid_h)

    int grid_w = 0;
    int grid_h = 0;
    float detected_cell_x = 0.0f;
    float detected_cell_y = 0.0f;
};

} // namespace bitsmap

// --- include/bitsmap/palettes.hpp ---
#include <string>
#include <vector>

namespace bitsmap {

// Return a built-in retro hardware or curated pixel-art palette.
std::vector<ColorRGBA> get_builtin_palette(BuiltinPalette palette);
const char* builtin_palette_name(BuiltinPalette palette);

// Parse palette files / strings (Lospec .hex, GIMP .gpl, JASC .pal, or comma-separated hex).
std::vector<ColorRGBA> parse_palette_hex(const std::string& text);
std::vector<ColorRGBA> parse_palette_gpl(const std::string& text);
std::vector<ColorRGBA> parse_palette_jasc(const std::string& text);
std::vector<ColorRGBA> parse_palette_auto(const std::string& text);

// Serialize a palette for interchange with Aseprite, GIMP, Lospec, etc.
std::string export_palette_hex(const std::vector<ColorRGBA>& palette);
std::string export_palette_gpl(const std::vector<ColorRGBA>& palette, const std::string& name = "Bitsmap Palette");

} // namespace bitsmap

// --- include/bitsmap/processor.hpp ---
namespace bitsmap {

// Build a curated starting configuration for common pixel-art workflows.
ProcessOptions make_process_options(ProcessPreset preset);

// Run the full Bitsmap pipeline on an RGBA8 image buffer.
ProcessResult process_rgba(const uint8_t* rgba, int width, int height, const ProcessOptions& opts);

// Generate a procedural gradient and run it through the palette + dither pipeline.
ProcessResult generate_gradient(const ProcessOptions& opts);

// Export the native-grid indexed pixel art & palette as a C/C++ header byte array (for GB/NES/GBA/homebrew).
std::string export_c_header(const ProcessResult& res, const std::string& symbol_name = "sprite");

} // namespace bitsmap

#endif // BITSMAP_HPP_INCLUDED

#ifdef BITSMAP_IMPLEMENTATION
#ifndef BITSMAP_IMPLEMENTATION_INCLUDED
#define BITSMAP_IMPLEMENTATION_INCLUDED

// --- src/core/internal.hpp ---
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace bitsmap {
namespace detail {

constexpr float kPi = 3.14159265358979323846f;

struct LinRGB {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

struct Oklab {
    float L = 0.0f;
    float a = 0.0f;
    float b = 0.0f;
};

struct PaletteEntry {
    ColorRGBA rgba{};
    LinRGB lin{};
    Oklab lab{};
};

inline float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline uint8_t float_to_u8(float v) {
    float c = clamp01(v) * 255.0f + 0.5f;
    int iv = static_cast<int>(c);
    if (iv < 0) return 0;
    if (iv > 255) return 255;
    return static_cast<uint8_t>(iv);
}

inline float srgb_to_linear_f(float c) {
    c = clamp01(c);
    return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

inline float linear_to_srgb_f(float c) {
    c = clamp01(c);
    return (c <= 0.0031308f) ? (12.92f * c) : (1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f);
}

inline const std::array<float, 256>& srgb_to_linear_lut() {
    static const std::array<float, 256> lut = []() {
        std::array<float, 256> t{};
        for (int i = 0; i < 256; ++i) {
            t[i] = srgb_to_linear_f(static_cast<float>(i) / 255.0f);
        }
        return t;
    }();
    return lut;
}

inline float srgb_to_linear_u8(uint8_t c) {
    return srgb_to_linear_lut()[c];
}

inline LinRGB srgb_to_linear(ColorRGBA c) {
    const auto& lut = srgb_to_linear_lut();
    return { lut[c.r], lut[c.g], lut[c.b] };
}

inline ColorRGBA linear_to_srgb(LinRGB c, uint8_t a = 255) {
    return {
        float_to_u8(linear_to_srgb_f(c.r)),
        float_to_u8(linear_to_srgb_f(c.g)),
        float_to_u8(linear_to_srgb_f(c.b)),
        a
    };
}

// Björn Ottosson's Oklab color space (linear sRGB <-> Oklab)
inline Oklab linear_to_oklab(LinRGB c) {
    float l = 0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b;
    float m = 0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b;
    float s = 0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b;

    float l_ = std::cbrtf(l > 0.0f ? l : 0.0f);
    float m_ = std::cbrtf(m > 0.0f ? m : 0.0f);
    float s_ = std::cbrtf(s > 0.0f ? s : 0.0f);

    return {
        0.2104542553f * l_ + 0.7936177850f * m_ - 0.0040720468f * s_,
        1.9779984951f * l_ - 2.4285922050f * m_ + 0.4505937099f * s_,
        0.0259040371f * l_ + 0.7827717662f * m_ - 0.8086757660f * s_
    };
}

inline LinRGB oklab_to_linear(Oklab c) {
    float l_ = c.L + 0.3963377774f * c.a + 0.2158037573f * c.b;
    float m_ = c.L - 0.1055613458f * c.a - 0.0638541728f * c.b;
    float s_ = c.L - 0.0894841775f * c.a - 1.2914855480f * c.b;

    float l = l_ * l_ * l_;
    float m = m_ * m_ * m_;
    float s = s_ * s_ * s_;

    return {
        +4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
        -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
        -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s
    };
}

inline Oklab srgb_to_oklab(ColorRGBA c) {
    return linear_to_oklab(srgb_to_linear(c));
}

inline ColorRGBA oklab_to_srgb(Oklab c, uint8_t a = 255) {
    return linear_to_srgb(oklab_to_linear(c), a);
}

inline float oklab_dist_sq(Oklab x, Oklab y) {
    float dL = x.L - y.L;
    float da = x.a - y.a;
    float db = x.b - y.b;
    return dL * dL + da * da + db * db;
}

inline std::vector<PaletteEntry> prepare_palette(const std::vector<ColorRGBA>& pal) {
    std::vector<PaletteEntry> out;
    out.reserve(pal.size());
    for (const auto& c : pal) {
        PaletteEntry e{};
        e.rgba = c;
        e.lin = srgb_to_linear(c);
        e.lab = linear_to_oklab(e.lin);
        out.push_back(e);
    }
    return out;
}

inline float color_dist_sq_srgb_f(float r, float g, float b, const Oklab& lab,
                                  const PaletteEntry& p, ColorMetric metric) {
    switch (metric) {
        case ColorMetric::Oklab:
            return oklab_dist_sq(lab, p.lab);
        case ColorMetric::Redmean: {
            float pr = static_cast<float>(p.rgba.r);
            float pg = static_cast<float>(p.rgba.g);
            float pb = static_cast<float>(p.rgba.b);
            float rmean = 0.5f * (r + pr);
            float dr = r - pr;
            float dg = g - pg;
            float db = b - pb;
            return (2.0f + rmean / 256.0f) * dr * dr +
                   4.0f * dg * dg +
                   (2.0f + (255.0f - rmean) / 256.0f) * db * db;
        }
        case ColorMetric::RGB:
        default: {
            float dr = r - static_cast<float>(p.rgba.r);
            float dg = g - static_cast<float>(p.rgba.g);
            float db = b - static_cast<float>(p.rgba.b);
            return dr * dr + dg * dg + db * db;
        }
    }
}

inline int find_nearest_palette_index(float r_srgb, float g_srgb, float b_srgb,
                                      const std::vector<PaletteEntry>& pal,
                                      ColorMetric metric) {
    if (pal.empty()) return 0;
    float rc = r_srgb < 0.0f ? 0.0f : (r_srgb > 255.0f ? 255.0f : r_srgb);
    float gc = g_srgb < 0.0f ? 0.0f : (g_srgb > 255.0f ? 255.0f : g_srgb);
    float bc = b_srgb < 0.0f ? 0.0f : (b_srgb > 255.0f ? 255.0f : b_srgb);

    Oklab lab{};
    if (metric == ColorMetric::Oklab) {
        LinRGB lin{
            srgb_to_linear_f(rc / 255.0f),
            srgb_to_linear_f(gc / 255.0f),
            srgb_to_linear_f(bc / 255.0f)
        };
        lab = linear_to_oklab(lin);
    }

    int best = 0;
    float best_d = std::numeric_limits<float>::max();
    for (int i = 0; i < static_cast<int>(pal.size()); ++i) {
        float d = color_dist_sq_srgb_f(rc, gc, bc, lab, pal[i], metric);
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

// --- Cross-module internal declarations ---

std::vector<ColorRGBA> quantize_oklab_kmeans(const ImageRGBA& img, int max_colors, uint8_t alpha_threshold);
std::vector<ColorRGBA> quantize_median_cut(const ImageRGBA& img, int max_colors, uint8_t alpha_threshold);

struct GridSnapResult {
    ImageRGBA image;
    float cell_x = 0.0f;
    float cell_y = 0.0f;
};

GridSnapResult resample_auto_grid_snap(const ImageRGBA& src, const GridSnapOptions& opts, uint8_t alpha_threshold);

void dither_and_map(const ImageRGBA& src,
                    const std::vector<ColorRGBA>& palette,
                    const ProcessOptions& opts,
                    ImageRGBA& out_rgba,
                    std::vector<uint8_t>& out_indexed);

} // namespace detail
} // namespace bitsmap

// --- src/core/palettes.cpp ---
namespace bitsmap {

namespace detail {

static ColorRGBA hex_rgb(uint32_t rgb) {
    return {
        static_cast<uint8_t>((rgb >> 16) & 0xFF),
        static_cast<uint8_t>((rgb >> 8) & 0xFF),
        static_cast<uint8_t>(rgb & 0xFF),
        255
    };
}

static std::vector<ColorRGBA> from_hex_list(const uint32_t* data, size_t count) {
    std::vector<ColorRGBA> out;
    out.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        out.push_back(hex_rgb(data[i]));
    }
    return out;
}

static bool parse_hex_token(const std::string& tok, ColorRGBA& out) {
    std::string s = tok;
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s.erase(0, 2);
    if (s.size() != 6 && s.size() != 8) return false;
    for (char ch : s) {
        if (!std::isxdigit(static_cast<unsigned char>(ch))) return false;
    }
    auto byte_at = [&](size_t idx) -> uint8_t {
        auto hex_val = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
            return 10 + (c - 'A');
        };
        return static_cast<uint8_t>((hex_val(s[idx]) << 4) | hex_val(s[idx + 1]));
    };
    out.r = byte_at(0);
    out.g = byte_at(2);
    out.b = byte_at(4);
    out.a = (s.size() == 8) ? byte_at(6) : 255;
    return true;
}

static void sort_palette_by_lightness(std::vector<ColorRGBA>& pal) {
    std::sort(pal.begin(), pal.end(), [](const ColorRGBA& a, const ColorRGBA& b) {
        Oklab la = srgb_to_oklab(a);
        Oklab lb = srgb_to_oklab(b);
        if (std::fabs(la.L - lb.L) > 1e-4f) return la.L < lb.L;
        if (std::fabs(la.a - lb.a) > 1e-4f) return la.a < lb.a;
        return la.b < lb.b;
    });
}

static uint32_t pack_rgb24(ColorRGBA c) {
    return (static_cast<uint32_t>(c.r) << 16) |
           (static_cast<uint32_t>(c.g) << 8) |
           static_cast<uint32_t>(c.b);
}

static void deduplicate_palette(std::vector<ColorRGBA>& pal) {
    std::vector<ColorRGBA> unique;
    unique.reserve(pal.size());
    for (const auto& c : pal) {
        bool dup = false;
        for (const auto& u : unique) {
            if (u.r == c.r && u.g == c.g && u.b == c.b) {
                dup = true;
                break;
            }
        }
        if (!dup) unique.push_back(c);
    }
    pal.swap(unique);
}

std::vector<ColorRGBA> quantize_oklab_kmeans(const ImageRGBA& img, int max_colors, uint8_t alpha_threshold) {
    max_colors = std::clamp(max_colors, 2, 256);
    if (img.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    const int total_px = img.width * img.height;
    const int stride = std::max(1, total_px / 16384);

    struct Sample {
        Oklab lab;
        ColorRGBA rgb;
        uint32_t packed;
        int weight;
    };

    std::vector<uint32_t> raw_packed;
    raw_packed.reserve(static_cast<size_t>(total_px / stride) + 1);
    for (int i = 0; i < total_px; i += stride) {
        const uint8_t* p = &img.pixels[static_cast<size_t>(i) * 4];
        if (p[3] < alpha_threshold) continue;
        ColorRGBA c{ p[0], p[1], p[2], 255 };
        raw_packed.push_back(pack_rgb24(c));
    }

    if (raw_packed.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    // Aggregate identical colors into weighted samples for speed and accuracy
    std::sort(raw_packed.begin(), raw_packed.end());
    std::vector<Sample> samples;
    samples.reserve(std::min<size_t>(raw_packed.size(), 4096));
    for (size_t i = 0; i < raw_packed.size(); ) {
        uint32_t key = raw_packed[i];
        size_t j = i + 1;
        while (j < raw_packed.size() && raw_packed[j] == key) ++j;
        ColorRGBA c = hex_rgb(key);
        samples.push_back({ srgb_to_oklab(c), c, key, static_cast<int>(j - i) });
        i = j;
    }

    // If the image already has <= max_colors unique colors, return them directly
    if (static_cast<int>(samples.size()) <= max_colors) {
        std::vector<ColorRGBA> exact;
        exact.reserve(samples.size());
        for (const auto& s : samples) exact.push_back(s.rgb);
        sort_palette_by_lightness(exact);
        return exact;
    }

    // Deterministic K-means++ initialization (farthest weighted distance in Oklab)
    // Start with the most frequent color (tie-broken deterministically by packed RGB)
    size_t first_idx = 0;
    for (size_t i = 1; i < samples.size(); ++i) {
        if (samples[i].weight > samples[first_idx].weight) {
            first_idx = i;
        }
    }

    std::vector<Oklab> centers;
    centers.reserve(static_cast<size_t>(max_colors));
    centers.push_back(samples[first_idx].lab);

    std::vector<float> min_dist_sq(samples.size(), std::numeric_limits<float>::max());
    for (int k = 1; k < max_colors; ++k) {
        const Oklab& last = centers.back();
        size_t best_idx = 0;
        double best_score = -1.0;

        for (size_t i = 0; i < samples.size(); ++i) {
            float d = oklab_dist_sq(samples[i].lab, last);
            if (d < min_dist_sq[i]) min_dist_sq[i] = d;
            // Weight slightly by sqrt(frequency) so outliers don't steal all slots,
            // while still preserving crisp accent/outline colors
            double score = static_cast<double>(min_dist_sq[i]) * std::sqrt(static_cast<double>(samples[i].weight));
            if (score > best_score) {
                best_score = score;
                best_idx = i;
            }
        }
        if (best_score <= 1e-12) break;
        centers.push_back(samples[best_idx].lab);
    }

    const int K = static_cast<int>(centers.size());
    std::vector<int> assign(samples.size(), 0);
    std::vector<double> sumL(K), sumA(K), sumB(K), sumW(K);

    // Lloyd iterations in Oklab
    constexpr int kMaxIters = 20;
    for (int iter = 0; iter < kMaxIters; ++iter) {
        std::fill(sumL.begin(), sumL.end(), 0.0);
        std::fill(sumA.begin(), sumA.end(), 0.0);
        std::fill(sumB.begin(), sumB.end(), 0.0);
        std::fill(sumW.begin(), sumW.end(), 0.0);

        int changed = 0;
        for (size_t i = 0; i < samples.size(); ++i) {
            const Oklab& s = samples[i].lab;
            int best_k = 0;
            float best_d = oklab_dist_sq(s, centers[0]);
            for (int k = 1; k < K; ++k) {
                float d = oklab_dist_sq(s, centers[k]);
                if (d < best_d) {
                    best_d = d;
                    best_k = k;
                }
            }
            if (assign[i] != best_k) {
                assign[i] = best_k;
                ++changed;
            }
            double w = static_cast<double>(samples[i].weight);
            sumL[best_k] += s.L * w;
            sumA[best_k] += s.a * w;
            sumB[best_k] += s.b * w;
            sumW[best_k] += w;
        }

        float max_shift = 0.0f;
        for (int k = 0; k < K; ++k) {
            if (sumW[k] > 0.0) {
                Oklab next{
                    static_cast<float>(sumL[k] / sumW[k]),
                    static_cast<float>(sumA[k] / sumW[k]),
                    static_cast<float>(sumB[k] / sumW[k])
                };
                max_shift = std::max(max_shift, oklab_dist_sq(centers[k], next));
                centers[k] = next;
            }
        }
        if (changed == 0 || max_shift < 1e-7f) break;
    }

    std::vector<ColorRGBA> pal;
    pal.reserve(K);
    for (int k = 0; k < K; ++k) {
        pal.push_back(oklab_to_srgb(centers[k], 255));
    }
    deduplicate_palette(pal);
    sort_palette_by_lightness(pal);
    return pal;
}

std::vector<ColorRGBA> quantize_median_cut(const ImageRGBA& img, int max_colors, uint8_t alpha_threshold) {
    max_colors = std::clamp(max_colors, 2, 256);
    if (img.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    const int total_px = img.width * img.height;
    const int stride = std::max(1, total_px / 32768);

    std::vector<ColorRGBA> pixels;
    pixels.reserve(static_cast<size_t>(total_px / stride) + 1);
    for (int i = 0; i < total_px; i += stride) {
        const uint8_t* p = &img.pixels[static_cast<size_t>(i) * 4];
        if (p[3] < alpha_threshold) continue;
        pixels.push_back({ p[0], p[1], p[2], 255 });
    }

    if (pixels.empty()) {
        return { {0, 0, 0, 255}, {255, 255, 255, 255} };
    }

    struct Box {
        size_t begin = 0;
        size_t end = 0;
        int range_r = 0, range_g = 0, range_b = 0;
        int longest_axis = 0;
        float score = 0.0f;
    };

    auto compute_box = [&](size_t begin, size_t end) -> Box {
        Box b{};
        b.begin = begin;
        b.end = end;
        uint8_t min_r = 255, max_r = 0;
        uint8_t min_g = 255, max_g = 0;
        uint8_t min_b = 255, max_b = 0;
        for (size_t i = begin; i < end; ++i) {
            min_r = std::min(min_r, pixels[i].r); max_r = std::max(max_r, pixels[i].r);
            min_g = std::min(min_g, pixels[i].g); max_g = std::max(max_g, pixels[i].g);
            min_b = std::min(min_b, pixels[i].b); max_b = std::max(max_b, pixels[i].b);
        }
        b.range_r = max_r - min_r;
        b.range_g = max_g - min_g;
        b.range_b = max_b - min_b;
        // Perceptual axis weights (G > R > B)
        float wr = b.range_r * 0.299f;
        float wg = b.range_g * 0.587f;
        float wb = b.range_b * 0.114f;
        if (wg >= wr && wg >= wb) {
            b.longest_axis = 1;
            b.score = wg;
        } else if (wr >= wb) {
            b.longest_axis = 0;
            b.score = wr;
        } else {
            b.longest_axis = 2;
            b.score = wb;
        }
        // Favor boxes with both wide color span and significant pixel count
        b.score *= std::sqrt(static_cast<float>(end - begin));
        return b;
    };

    std::vector<Box> boxes;
    boxes.reserve(static_cast<size_t>(max_colors));
    boxes.push_back(compute_box(0, pixels.size()));

    while (static_cast<int>(boxes.size()) < max_colors) {
        size_t best_idx = boxes.size();
        float best_score = 0.0f;
        for (size_t i = 0; i < boxes.size(); ++i) {
            if (boxes[i].end - boxes[i].begin < 2) continue;
            if (boxes[i].range_r == 0 && boxes[i].range_g == 0 && boxes[i].range_b == 0) continue;
            if (boxes[i].score > best_score) {
                best_score = boxes[i].score;
                best_idx = i;
            }
        }
        if (best_idx == boxes.size()) break;

        Box target = boxes[best_idx];
        size_t mid = target.begin + (target.end - target.begin) / 2;
        int axis = target.longest_axis;
        std::nth_element(
            pixels.begin() + static_cast<std::ptrdiff_t>(target.begin),
            pixels.begin() + static_cast<std::ptrdiff_t>(mid),
            pixels.begin() + static_cast<std::ptrdiff_t>(target.end),
            [axis](const ColorRGBA& a, const ColorRGBA& b) {
                if (axis == 0) return a.r < b.r;
                if (axis == 1) return a.g < b.g;
                return a.b < b.b;
            }
        );

        boxes[best_idx] = compute_box(target.begin, mid);
        boxes.push_back(compute_box(mid, target.end));
    }

    std::vector<ColorRGBA> pal;
    pal.reserve(boxes.size());
    for (const auto& b : boxes) {
        if (b.end <= b.begin) continue;
        uint64_t sr = 0, sg = 0, sb = 0;
        for (size_t i = b.begin; i < b.end; ++i) {
            sr += pixels[i].r;
            sg += pixels[i].g;
            sb += pixels[i].b;
        }
        uint64_t n = b.end - b.begin;
        pal.push_back({
            static_cast<uint8_t>((sr + n / 2) / n),
            static_cast<uint8_t>((sg + n / 2) / n),
            static_cast<uint8_t>((sb + n / 2) / n),
            255
        });
    }
    deduplicate_palette(pal);
    sort_palette_by_lightness(pal);
    return pal;
}

} // namespace detail

const char* builtin_palette_name(BuiltinPalette palette) {
    switch (palette) {
        case BuiltinPalette::GameBoy:       return "Game Boy (DMG)";
        case BuiltinPalette::GameBoyPocket: return "Game Boy Pocket";
        case BuiltinPalette::OneBit:        return "1-Bit Monochrome";
        case BuiltinPalette::CGA4:          return "CGA 4-Color";
        case BuiltinPalette::NES:           return "NES (2C02)";
        case BuiltinPalette::C64:           return "Commodore 64";
        case BuiltinPalette::PICO8:         return "PICO-8";
        case BuiltinPalette::DB16:          return "DawnBringer 16";
        case BuiltinPalette::Sweetie16:     return "Sweetie 16";
        case BuiltinPalette::Endesga32:     return "Endesga 32";
        case BuiltinPalette::Doom:          return "Doom (PLAYPAL)";
        case BuiltinPalette::VGA16:         return "EGA / VGA 16";
        default:                            return "Unknown";
    }
}

std::vector<ColorRGBA> get_builtin_palette(BuiltinPalette palette) {
    using namespace detail;
    switch (palette) {
        case BuiltinPalette::GameBoy: {
            static constexpr uint32_t k[] = { 0x0F380F, 0x306230, 0x8BAC0F, 0x9BBC0F };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::GameBoyPocket: {
            static constexpr uint32_t k[] = { 0x1F1F1F, 0x5E5E5E, 0xA8A89A, 0xE3E6D8 };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::OneBit: {
            static constexpr uint32_t k[] = { 0x000000, 0xFFFFFF };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::CGA4: {
            static constexpr uint32_t k[] = { 0x000000, 0x55FFFF, 0xFF55FF, 0xFFFFFF };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::NES: {
            static constexpr uint32_t k[] = {
                0x545454, 0x001E74, 0x081090, 0x300088, 0x440064, 0x5C0030, 0x540400, 0x3C1800,
                0x202A00, 0x083A00, 0x004000, 0x003C00, 0x00323C, 0x000000,
                0x989698, 0x084CC4, 0x3032EC, 0x5C1EE4, 0x8814B0, 0xA01464, 0x982220, 0x783C00,
                0x545A00, 0x287200, 0x087C00, 0x007628, 0x006678,
                0xECEEEC, 0x4C9AEC, 0x787CEC, 0xB062EC, 0xE454EC, 0xEC58B4, 0xEC6A64, 0xD48820,
                0xA0AA00, 0x74C400, 0x4CD020, 0x38CC6C, 0x38B4CC, 0x3C3C3C,
                0xA8CCEC, 0xBCBCEC, 0xD4B2EC, 0xECAEEC, 0xECAED4, 0xECB4B0, 0xE4C490, 0xCCD278,
                0xB4DE78, 0xA8E290, 0x98E2B4, 0xA0D6E4, 0xA0A2A0
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::C64: {
            static constexpr uint32_t k[] = {
                0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879, 0xB8C76F,
                0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284, 0x6C5EB5, 0x959595
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::PICO8: {
            static constexpr uint32_t k[] = {
                0x000000, 0x1D2B53, 0x7E2553, 0x008751, 0xAB5236, 0x5F574F, 0xC2C3C7, 0xFFF1E8,
                0xFF004D, 0xFFA300, 0xFFEC27, 0x00E436, 0x29ADFF, 0x83769C, 0xFF77A8, 0xFFCCAA
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::DB16: {
            static constexpr uint32_t k[] = {
                0x140C1C, 0x442434, 0x30346D, 0x4E4A4E, 0x854C30, 0x346524, 0xD04648, 0x757161,
                0x597DCE, 0xD27D2C, 0x8595A1, 0x6DAA2C, 0xD2AA99, 0x6DC2CA, 0xDAD45E, 0xDEEED6
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::Sweetie16: {
            static constexpr uint32_t k[] = {
                0x1A1C2C, 0x5D275D, 0xB13E53, 0xEF7D57, 0xFFCD75, 0xA7F070, 0x38B764, 0x257179,
                0x29366F, 0x3B5DC9, 0x41A6F6, 0x73EFF7, 0xF4F4F4, 0x94B0C2, 0x566C86, 0x333C57
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::Endesga32: {
            static constexpr uint32_t k[] = {
                0xBE4A2F, 0xD77643, 0xEAD4AA, 0xE4A672, 0xB86F50, 0x733E39, 0x3E2731, 0xA22633,
                0xE43B44, 0xF77622, 0xFEAE34, 0xFEE761, 0x63C74D, 0x3E8948, 0x265C42, 0x193C3E,
                0x124E89, 0x0099DB, 0x2CE8F5, 0xFFFFFF, 0xC0CBDC, 0x8B9BB4, 0x5A6988, 0x3A4466,
                0x262B44, 0x181425, 0xFF0044, 0x68386C, 0xB55088, 0xF6757A, 0xE8B796, 0xC28569
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::Doom: {
            // Curated iconic 32-color Doom PLAYPAL ramp (grays, reds, browns, greens, blues, flesh)
            static constexpr uint32_t k[] = {
                0x000000, 0x1F170B, 0x3B2B17, 0x573F23, 0x775733, 0x9B7347, 0xBF9763, 0xDFBF8B,
                0x272727, 0x474747, 0x6B6B6B, 0x8F8F8F, 0xB3B3B3, 0xD7D7D7, 0xFFFFFF, 0x430000,
                0x7B0000, 0xB30000, 0xEF0000, 0xFF4747, 0xFF9B9B, 0x13230B, 0x274717, 0x436B2B,
                0x679347, 0x8FBF6B, 0x000053, 0x00009B, 0x0000DF, 0x5353FF, 0xB39B00, 0xFFFF00
            };
            return from_hex_list(k, std::size(k));
        }
        case BuiltinPalette::VGA16:
        default: {
            static constexpr uint32_t k[] = {
                0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
                0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
            };
            return from_hex_list(k, std::size(k));
        }
    }
}

std::vector<ColorRGBA> parse_palette_hex(const std::string& text) {
    std::vector<ColorRGBA> out;
    std::string tok;
    auto flush = [&]() {
        if (tok.empty()) return;
        ColorRGBA c{};
        if (detail::parse_hex_token(tok, c)) {
            out.push_back(c);
        }
        tok.clear();
    };
    for (char ch : text) {
        if (std::isspace(static_cast<unsigned char>(ch)) || ch == ',' || ch == ';') {
            flush();
        } else {
            tok.push_back(ch);
        }
    }
    flush();
    return out;
}

std::vector<ColorRGBA> parse_palette_gpl(const std::string& text) {
    std::vector<ColorRGBA> out;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        size_t pos = line.find_first_not_of(" \t\r\n");
        if (pos == std::string::npos) continue;
        if (line[pos] == '#') continue;
        if (line.rfind("GIMP", pos) == pos || line.rfind("Name:", pos) == pos || line.rfind("Columns:", pos) == pos) {
            continue;
        }
        std::istringstream ls(line.substr(pos));
        int r = -1, g = -1, b = -1;
        if (ls >> r >> g >> b) {
            if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
                out.push_back({ static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255 });
            }
        }
    }
    return out;
}

std::vector<ColorRGBA> parse_palette_jasc(const std::string& text) {
    std::vector<ColorRGBA> out;
    std::istringstream iss(text);
    std::string line;
    int header_lines = 0;
    while (std::getline(iss, line)) {
        size_t pos = line.find_first_not_of(" \t\r\n");
        if (pos == std::string::npos) continue;
        if (header_lines == 0 && line.rfind("JASC-PAL", pos) == pos) {
            header_lines = 1;
            continue;
        }
        if (header_lines == 1) { // version "0100"
            header_lines = 2;
            continue;
        }
        if (header_lines == 2) { // count
            header_lines = 3;
            continue;
        }
        std::istringstream ls(line.substr(pos));
        int r = -1, g = -1, b = -1;
        if (ls >> r >> g >> b) {
            if (r >= 0 && r <= 255 && g >= 0 && g <= 255 && b >= 0 && b <= 255) {
                out.push_back({ static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255 });
            }
        }
    }
    return out;
}

std::vector<ColorRGBA> parse_palette_auto(const std::string& text) {
    if (text.find("GIMP Palette") != std::string::npos) {
        return parse_palette_gpl(text);
    }
    if (text.find("JASC-PAL") != std::string::npos) {
        return parse_palette_jasc(text);
    }
    auto hex = parse_palette_hex(text);
    if (!hex.empty()) return hex;
    return parse_palette_gpl(text);
}

std::string export_palette_hex(const std::vector<ColorRGBA>& palette) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(palette.size() * 7);
    for (const auto& c : palette) {
        out.push_back(kHex[(c.r >> 4) & 0xF]);
        out.push_back(kHex[c.r & 0xF]);
        out.push_back(kHex[(c.g >> 4) & 0xF]);
        out.push_back(kHex[c.g & 0xF]);
        out.push_back(kHex[(c.b >> 4) & 0xF]);
        out.push_back(kHex[c.b & 0xF]);
        out.push_back('\n');
    }
    return out;
}

std::string export_palette_gpl(const std::vector<ColorRGBA>& palette, const std::string& name) {
    std::ostringstream oss;
    oss << "GIMP Palette\n";
    oss << "Name: " << name << "\n";
    oss << "Columns: 8\n#\n";
    for (size_t i = 0; i < palette.size(); ++i) {
        const auto& c = palette[i];
        oss << static_cast<int>(c.r) << ' '
            << static_cast<int>(c.g) << ' '
            << static_cast<int>(c.b) << "\tColor " << i << '\n';
    }
    return oss.str();
}

} // namespace bitsmap

// --- src/core/grid_snap.cpp ---
namespace bitsmap {
namespace detail {

static void compute_edge_profiles(const ImageRGBA& src,
                                  std::vector<float>& ex,
                                  std::vector<float>& ey) {
    const int w = src.width;
    const int h = src.height;
    ex.assign(static_cast<size_t>(w + 1), 0.0f);
    ey.assign(static_cast<size_t>(h + 1), 0.0f);

    if (w < 2 || h < 2) return;

    // Precompute Oklab + alpha for fast perceptual gradient projection
    std::vector<Oklab> lab(static_cast<size_t>(w) * static_cast<size_t>(h));
    std::vector<float> alpha(static_cast<size_t>(w) * static_cast<size_t>(h));
    for (int i = 0; i < w * h; ++i) {
        const uint8_t* p = &src.pixels[static_cast<size_t>(i) * 4];
        lab[i] = srgb_to_oklab({ p[0], p[1], p[2], p[3] });
        alpha[i] = static_cast<float>(p[3]) / 255.0f;
    }

    auto diff = [&](int idx0, int idx1) -> float {
        float dL = lab[idx0].L - lab[idx1].L;
        float da = lab[idx0].a - lab[idx1].a;
        float db = lab[idx0].b - lab[idx1].b;
        float dA = alpha[idx0] - alpha[idx1];
        float cdist = std::sqrt(dL * dL + da * da + db * db);
        return cdist + 0.5f * std::fabs(dA);
    };

    for (int y = 0; y < h; ++y) {
        const int row = y * w;
        for (int x = 1; x < w; ++x) {
            ex[x] += diff(row + x - 1, row + x);
        }
    }
    for (int y = 1; y < h; ++y) {
        const int row0 = (y - 1) * w;
        const int row1 = y * w;
        for (int x = 0; x < w; ++x) {
            ey[y] += diff(row0 + x, row1 + x);
        }
    }

    const float inv_h = 1.0f / static_cast<float>(h);
    const float inv_w = 1.0f / static_cast<float>(w);
    for (int x = 1; x < w; ++x) ex[x] *= inv_h;
    for (int y = 1; y < h; ++y) ey[y] *= inv_w;
}

static float sample_profile_peak(const std::vector<float>& profile, float pos, float pitch) {
    int n = static_cast<int>(profile.size()) - 1;
    if (n <= 1) return 0.0f;
    int idx = static_cast<int>(std::lround(pos));
    if (idx <= 0 || idx >= n) return 0.0f;
    float v = profile[idx];
    // For cells >= 4px, allow ±1px local snap tolerance so drifted AI pixel grids
    // still register cleanly without overlapping adjacent teeth.
    if (pitch >= 4.0f) {
        if (idx > 1) v = std::max(v, 0.85f * profile[idx - 1]);
        if (idx + 1 < n) v = std::max(v, 0.85f * profile[idx + 1]);
    }
    return v;
}

static float sample_profile_linear(const std::vector<float>& profile, float pos) {
    int n = static_cast<int>(profile.size()) - 1;
    if (n <= 1) return 0.0f;
    if (pos <= 0.0f || pos >= static_cast<float>(n)) return 0.0f;
    int i0 = static_cast<int>(std::floor(pos));
    float f = pos - static_cast<float>(i0);
    int i1 = std::min(i0 + 1, n - 1);
    return profile[i0] * (1.0f - f) + profile[i1] * f;
}

struct PitchEstimate {
    float pitch = 4.0f;
    float confidence = 0.0f;
};

static PitchEstimate estimate_axis_pitch(const std::vector<float>& profile,
                                         int min_cell,
                                         int max_cell) {
    const int n = static_cast<int>(profile.size()) - 1;
    PitchEstimate best{};
    best.pitch = static_cast<float>(std::clamp(4, min_cell, std::max(min_cell, max_cell)));
    best.confidence = 0.0f;

    if (n < 4) return best;

    int lo = std::max(2, min_cell);
    int hi = std::min(max_cell, n / 3);
    if (hi < lo) {
        best.pitch = static_cast<float>(std::max(1, lo));
        return best;
    }

    // Total & mean edge energy across the axis
    double total_e = 0.0;
    for (int i = 1; i < n; ++i) total_e += profile[i];
    if (total_e <= 1e-6) {
        return best;
    }
    const float mean_e = static_cast<float>(total_e / std::max(1, n - 1));

    // Score each candidate period p (0.25px resolution) by:
    //   capture = (sum(on_grid) - sum(midpoints)) / total_e
    //   contrast = (mean(on_grid) - mean(midpoints)) / mean_e
    //   score = capture * sqrt(contrast)
    // Properties:
    //   - Even harmonics (2p, 4p) cancel out (midpoints also land on edges -> capture ~= 0).
    //   - Odd harmonics (3p) and huge cherry-picked periods have low capture (~1/3 or less).
    //   - Sub-periods (p/2) have half the contrast (half their teeth fall on flat interiors).
    float best_score = -1e9f;
    float best_pitch = best.pitch;

    for (int step = lo * 4; step <= hi * 4; ++step) {
        float p = static_cast<float>(step) * 0.25f;
        int phase_steps = std::clamp(static_cast<int>(std::ceil(p * 2.0f)), 4, 32);

        float best_phase_score = -1e9f;
        for (int ps = 0; ps < phase_steps; ++ps) {
            float phi = (static_cast<float>(ps) / static_cast<float>(phase_steps)) * p;
            float on_sum = 0.0f;
            float off_sum = 0.0f;
            int on_cnt = 0;
            int off_cnt = 0;

            for (float pos = phi + p; pos < static_cast<float>(n) - 0.5f; pos += p) {
                on_sum += sample_profile_peak(profile, pos, p);
                ++on_cnt;
            }
            for (float pos = phi + 0.5f * p; pos < static_cast<float>(n) - 0.5f; pos += p) {
                off_sum += sample_profile_linear(profile, pos);
                ++off_cnt;
            }

            if (on_cnt < 2 || off_cnt < 2) continue;
            float capture = (on_sum - off_sum) / static_cast<float>(total_e);
            float contrast = ((on_sum / static_cast<float>(on_cnt)) -
                              (off_sum / static_cast<float>(off_cnt))) / mean_e;
            if (capture <= 0.0f || contrast <= 0.0f) continue;

            float score = capture * std::sqrt(contrast);
            if (score > best_phase_score) {
                best_phase_score = score;
            }
        }

        if (best_phase_score > best_score) {
            best_score = best_phase_score;
            best_pitch = p;
        }
    }

    best.pitch = best_pitch;
    best.confidence = std::max(0.0f, best_score);
    return best;
}

static std::vector<int> snap_lattice_cuts(const std::vector<float>& profile,
                                          int length,
                                          float pitch,
                                          float tolerance) {
    if (length <= 1 || pitch <= 1.0f) {
        std::vector<int> trivial(static_cast<size_t>(length + 1));
        std::iota(trivial.begin(), trivial.end(), 0);
        return trivial;
    }

    float tol = std::clamp(tolerance, 0.05f, 0.65f);
    int d_min = std::max(1, static_cast<int>(std::floor(pitch * (1.0f - tol))));
    int d_max = std::min(length, std::max(d_min + 1, static_cast<int>(std::ceil(pitch * (1.0f + tol)))));

    // Normalize edge energy to [0..~3] range for well-scaled spring penalty
    float max_e = 0.0f;
    double sum_e = 0.0;
    for (int i = 1; i < length; ++i) {
        max_e = std::max(max_e, profile[i]);
        sum_e += profile[i];
    }
    float norm = (sum_e > 1e-6) ? static_cast<float>(sum_e / std::max(1, length - 1)) : 1.0f;
    if (max_e <= 1e-6f) norm = 1.0f;

    // Viterbi DP: maximize sum(normalized edge energy at cuts) - lambda * sum(((d - pitch)/pitch)^2)
    constexpr float kSpringLambda = 2.2f;
    const float neg_inf = -1e30f;

    std::vector<float> dp(static_cast<size_t>(length + 1), neg_inf);
    std::vector<int> parent(static_cast<size_t>(length + 1), -1);
    dp[0] = 0.0f;

    for (int x = 1; x <= length; ++x) {
        float edge_reward = (x < length) ? (profile[x] / norm) : 0.0f;
        int prev_lo = std::max(0, x - d_max);
        int prev_hi = x - d_min;

        // Allow a partial final cell at x == length if needed so DP always reaches length
        if (x == length && prev_hi < 0) {
            prev_hi = x - 1;
        }

        float best_val = neg_inf;
        int best_prev = -1;

        for (int prev = prev_lo; prev <= prev_hi; ++prev) {
            if (dp[prev] <= neg_inf * 0.5f) continue;
            float d = static_cast<float>(x - prev);
            float err = (d - pitch) / pitch;
            float score = dp[prev] + edge_reward - kSpringLambda * err * err;
            if (score > best_val) {
                best_val = score;
                best_prev = prev;
            }
        }

        // Fallback for trailing remainder at x == length
        if (x == length && best_prev < 0) {
            for (int prev = std::max(0, length - d_max); prev < length; ++prev) {
                if (dp[prev] <= neg_inf * 0.5f) continue;
                float d = static_cast<float>(length - prev);
                float err = (d - pitch) / pitch;
                float score = dp[prev] - kSpringLambda * err * err;
                if (score > best_val) {
                    best_val = score;
                    best_prev = prev;
                }
            }
        }

        dp[x] = best_val;
        parent[x] = best_prev;
    }

    // Backtrack
    std::vector<int> cuts;
    int cur = length;
    while (cur >= 0) {
        cuts.push_back(cur);
        if (cur == 0) break;
        int p = parent[cur];
        if (p < 0 || p >= cur) break;
        cur = p;
    }
    if (cuts.empty() || cuts.back() != 0) {
        // Uniform fallback if DP couldn't chain cleanly
        cuts.clear();
        int count = std::max(1, static_cast<int>(std::lround(static_cast<float>(length) / pitch)));
        for (int i = 0; i <= count; ++i) {
            cuts.push_back(static_cast<int>(std::lround(static_cast<float>(i * length) / static_cast<float>(count))));
        }
        return cuts;
    }

    std::reverse(cuts.begin(), cuts.end());
    return cuts;
}

static ColorRGBA vote_cell_color(const ImageRGBA& src,
                                 int x0, int y0, int x1, int y1,
                                 bool trim_border_mixels,
                                 uint8_t alpha_threshold) {
    int cw = x1 - x0;
    int ch = y1 - y0;
    if (cw <= 0 || ch <= 0) return { 0, 0, 0, 0 };

    // Trim 1px anti-aliased fringe when the cell is large enough
    int ix0 = x0, ix1 = x1;
    int iy0 = y0, iy1 = y1;
    if (trim_border_mixels) {
        if (cw >= 4) { ++ix0; --ix1; }
        if (ch >= 4) { ++iy0; --iy1; }
    }

    struct WeightedPx {
        ColorRGBA rgb;
        Oklab lab;
        uint16_t bin;
        int weight;
    };

    std::vector<WeightedPx> opaque;
    opaque.reserve(static_cast<size_t>((ix1 - ix0) * (iy1 - iy0)));

    int total_weight = 0;
    int opaque_weight = 0;

    float cx = 0.5f * static_cast<float>(ix0 + ix1 - 1);
    float cy = 0.5f * static_cast<float>(iy0 + iy1 - 1);

    for (int y = iy0; y < iy1; ++y) {
        for (int x = ix0; x < ix1; ++x) {
            const uint8_t* p = &src.pixels[(static_cast<size_t>(y) * static_cast<size_t>(src.width) + static_cast<size_t>(x)) * 4];
            // Center pixels get higher weight so residual border mixels lose the vote
            int w = 1;
            if (std::fabs(static_cast<float>(x) - cx) <= 0.6f &&
                std::fabs(static_cast<float>(y) - cy) <= 0.6f) {
                w = 2;
            }
            total_weight += w;
            if (p[3] < alpha_threshold) continue;
            opaque_weight += w;

            ColorRGBA c{ p[0], p[1], p[2], 255 };
            // 4-bit per channel RGB bin (4096 bins) for fast mode finding
            uint16_t bin = static_cast<uint16_t>(((c.r >> 4) << 8) | ((c.g >> 4) << 4) | (c.b >> 4));
            opaque.push_back({ c, srgb_to_oklab(c), bin, w });
        }
    }

    if (opaque.empty() || opaque_weight * 2 < total_weight) {
        return { 0, 0, 0, 0 };
    }
    if (opaque.size() == 1) {
        return opaque[0].rgb;
    }

    // Find the dominant color bin (mode)
    uint16_t best_bin = opaque[0].bin;
    int best_bin_w = 0;
    for (size_t i = 0; i < opaque.size(); ++i) {
        uint16_t b = opaque[i].bin;
        int w_sum = 0;
        for (size_t j = 0; j < opaque.size(); ++j) {
            if (opaque[j].bin == b) w_sum += opaque[j].weight;
        }
        if (w_sum > best_bin_w) {
            best_bin_w = w_sum;
            best_bin = b;
        }
    }

    // Compute mean Oklab of the winning bin
    Oklab seed{ 0.0f, 0.0f, 0.0f };
    float seed_w = 0.0f;
    for (const auto& px : opaque) {
        if (px.bin == best_bin) {
            float fw = static_cast<float>(px.weight);
            seed.L += px.lab.L * fw;
            seed.a += px.lab.a * fw;
            seed.b += px.lab.b * fw;
            seed_w += fw;
        }
    }
    seed.L /= seed_w;
    seed.a /= seed_w;
    seed.b /= seed_w;

    // Average all interior pixels within a tight Oklab radius of the winning mode
    // (suppresses JPEG/AI noise without letting contrasting border mixels bleed in)
    constexpr float kClusterRadiusSq = 0.0036f; // ~0.06 Oklab units
    Oklab acc{ 0.0f, 0.0f, 0.0f };
    float acc_w = 0.0f;
    for (const auto& px : opaque) {
        if (oklab_dist_sq(px.lab, seed) <= kClusterRadiusSq) {
            float fw = static_cast<float>(px.weight);
            acc.L += px.lab.L * fw;
            acc.a += px.lab.a * fw;
            acc.b += px.lab.b * fw;
            acc_w += fw;
        }
    }
    if (acc_w <= 0.0f) return oklab_to_srgb(seed, 255);
    acc.L /= acc_w;
    acc.a /= acc_w;
    acc.b /= acc_w;
    return oklab_to_srgb(acc, 255);
}

GridSnapResult resample_auto_grid_snap(const ImageRGBA& src,
                                       const GridSnapOptions& opts,
                                       uint8_t alpha_threshold) {
    GridSnapResult res{};
    if (src.empty()) return res;

    std::vector<float> ex, ey;
    compute_edge_profiles(src, ex, ey);

    int min_c = std::max(2, opts.min_cell_size);
    int max_c = std::max(min_c, opts.max_cell_size);

    PitchEstimate px = estimate_axis_pitch(ex, min_c, max_c);
    PitchEstimate py = estimate_axis_pitch(ey, min_c, max_c);

    // If one axis has strong grid confidence and the other is weak (e.g. horizontal stripes),
    // harmonize them; if both are strong and within 10% of each other, average for clean square pixels.
    float pitch_x = px.pitch;
    float pitch_y = py.pitch;
    if (px.confidence > 0.15f && py.confidence < 0.05f) {
        pitch_y = pitch_x;
    } else if (py.confidence > 0.15f && px.confidence < 0.05f) {
        pitch_x = pitch_y;
    } else if (std::fabs(pitch_x - pitch_y) / std::max(pitch_x, pitch_y) <= 0.10f) {
        float avg = 0.5f * (pitch_x + pitch_y);
        pitch_x = avg;
        pitch_y = avg;
    }

    std::vector<int> cuts_x = snap_lattice_cuts(ex, src.width, pitch_x, opts.snap_tolerance);
    std::vector<int> cuts_y = snap_lattice_cuts(ey, src.height, pitch_y, opts.snap_tolerance);

    const int out_w = std::max(1, static_cast<int>(cuts_x.size()) - 1);
    const int out_h = std::max(1, static_cast<int>(cuts_y.size()) - 1);

    res.image.width = out_w;
    res.image.height = out_h;
    res.image.pixels.resize(static_cast<size_t>(out_w) * static_cast<size_t>(out_h) * 4, 0);
    res.cell_x = static_cast<float>(src.width) / static_cast<float>(out_w);
    res.cell_y = static_cast<float>(src.height) / static_cast<float>(out_h);

    for (int gy = 0; gy < out_h; ++gy) {
        for (int gx = 0; gx < out_w; ++gx) {
            ColorRGBA c = vote_cell_color(
                src,
                cuts_x[gx], cuts_y[gy],
                cuts_x[gx + 1], cuts_y[gy + 1],
                opts.trim_border_mixels,
                alpha_threshold
            );
            size_t dst = (static_cast<size_t>(gy) * static_cast<size_t>(out_w) + static_cast<size_t>(gx)) * 4;
            res.image.pixels[dst + 0] = c.r;
            res.image.pixels[dst + 1] = c.g;
            res.image.pixels[dst + 2] = c.b;
            res.image.pixels[dst + 3] = c.a;
        }
    }

    return res;
}

} // namespace detail
} // namespace bitsmap

// --- src/core/dither.cpp ---
namespace bitsmap {
namespace detail {

static constexpr uint8_t kBayer2x2[4] = {
    0, 2,
    3, 1
};

static constexpr uint8_t kBayer4x4[16] = {
     0,  8,  2, 10,
    12,  4, 14,  6,
     3, 11,  1,  9,
    15,  7, 13,  5
};

static constexpr uint8_t kBayer8x8[64] = {
     0, 32,  8, 40,  2, 34, 10, 42,
    48, 16, 56, 24, 50, 18, 58, 26,
    12, 44,  4, 36, 14, 46,  6, 38,
    60, 28, 52, 20, 62, 30, 54, 22,
     3, 35, 11, 43,  1, 33,  9, 41,
    51, 19, 59, 27, 49, 17, 57, 25,
    15, 47,  7, 39, 13, 45,  5, 37,
    63, 31, 55, 23, 61, 29, 53, 21
};

static constexpr uint8_t kCluster4x4[16] = {
    12,  5,  6, 13,
     4,  0,  1,  7,
    11,  3,  2,  8,
    15, 10,  9, 14
};

static constexpr uint8_t kCluster8x8[64] = {
    24, 10, 12, 26, 35, 47, 49, 37,
     8,  0,  2, 14, 45, 59, 61, 51,
    22,  6,  4, 16, 43, 57, 63, 53,
    30, 20, 18, 28, 33, 41, 55, 39,
    34, 46, 48, 36, 25, 11, 13, 27,
    44, 58, 60, 50,  9,  1,  3, 15,
    42, 56, 62, 52, 23,  7,  5, 17,
    32, 40, 54, 38, 31, 21, 19, 29
};

// Tileable 16x16 blue-noise threshold map (generated lazily once via toroidal void-and-cluster)
static const std::array<float, 256>& blue_noise_16x16() {
    static const std::array<float, 256> lut = []() {
        constexpr int N = 16;
        constexpr int M = N * N;
        std::array<int, M> rank{};
        rank.fill(-1);

        // Precompute toroidal Gaussian energy kernel (sigma = 1.5)
        std::array<float, M> kernel{};
        for (int dy = 0; dy < N; ++dy) {
            int sy = dy <= N / 2 ? dy : dy - N;
            for (int dx = 0; dx < N; ++dx) {
                int sx = dx <= N / 2 ? dx : dx - N;
                float d2 = static_cast<float>(sx * sx + sy * sy);
                kernel[dy * N + dx] = std::exp(-d2 / (2.0f * 1.5f * 1.5f));
            }
        }

        std::array<float, M> energy{};
        energy.fill(0.0f);

        auto add_point = [&](int px, int py, int r) {
            rank[py * N + px] = r;
            for (int y = 0; y < N; ++y) {
                int dy = (y - py + N) & (N - 1);
                for (int x = 0; x < N; ++x) {
                    int dx = (x - px + N) & (N - 1);
                    energy[y * N + x] += kernel[dy * N + dx];
                }
            }
        };

        // Deterministic seed point
        add_point(3, 5, 0);
        for (int r = 1; r < M; ++r) {
            int best_idx = 0;
            float best_e = std::numeric_limits<float>::max();
            for (int i = 0; i < M; ++i) {
                if (rank[i] >= 0) continue;
                // Deterministic micro-tiebreaker to prevent axis-aligned patterns
                float tie = static_cast<float>(((i * 73 + r * 37) & 255)) * 1e-6f;
                float e = energy[i] + tie;
                if (e < best_e) {
                    best_e = e;
                    best_idx = i;
                }
            }
            add_point(best_idx % N, best_idx / N, r);
        }

        std::array<float, M> out{};
        for (int i = 0; i < M; ++i) {
            out[i] = (static_cast<float>(rank[i]) + 0.5f) / static_cast<float>(M) - 0.5f;
        }
        return out;
    }();
    return lut;
}

static float ordered_threshold(DitherMode mode, int x, int y) {
    switch (mode) {
        case DitherMode::Bayer2x2:
            return (static_cast<float>(kBayer2x2[((y & 1) << 1) | (x & 1)]) + 0.5f) / 4.0f - 0.5f;
        case DitherMode::Bayer4x4:
            return (static_cast<float>(kBayer4x4[((y & 3) << 2) | (x & 3)]) + 0.5f) / 16.0f - 0.5f;
        case DitherMode::Bayer8x8:
            return (static_cast<float>(kBayer8x8[((y & 7) << 3) | (x & 7)]) + 0.5f) / 64.0f - 0.5f;
        case DitherMode::Cluster4x4:
            return (static_cast<float>(kCluster4x4[((y & 3) << 2) | (x & 3)]) + 0.5f) / 16.0f - 0.5f;
        case DitherMode::Cluster8x8:
            return (static_cast<float>(kCluster8x8[((y & 7) << 3) | (x & 7)]) + 0.5f) / 64.0f - 0.5f;
        case DitherMode::BlueNoise:
            return blue_noise_16x16()[((y & 15) << 4) | (x & 15)];
        default:
            return 0.0f;
    }
}

static bool is_ordered_dither(DitherMode mode) {
    return mode == DitherMode::Bayer2x2 ||
           mode == DitherMode::Bayer4x4 ||
           mode == DitherMode::Bayer8x8 ||
           mode == DitherMode::Cluster4x4 ||
           mode == DitherMode::Cluster8x8 ||
           mode == DitherMode::BlueNoise;
}

static float estimate_palette_spread(const std::vector<PaletteEntry>& pal) {
    if (pal.size() <= 1) return 64.0f;
    // Average nearest-neighbor Euclidean sRGB distance per channel
    double sum = 0.0;
    for (size_t i = 0; i < pal.size(); ++i) {
        float best = std::numeric_limits<float>::max();
        for (size_t j = 0; j < pal.size(); ++j) {
            if (i == j) continue;
            float dr = static_cast<float>(pal[i].rgba.r) - static_cast<float>(pal[j].rgba.r);
            float dg = static_cast<float>(pal[i].rgba.g) - static_cast<float>(pal[j].rgba.g);
            float db = static_cast<float>(pal[i].rgba.b) - static_cast<float>(pal[j].rgba.b);
            float d = std::sqrt((dr * dr + dg * dg + db * db) / 3.0f);
            if (d < best) best = d;
        }
        sum += best;
    }
    float avg = static_cast<float>(sum / static_cast<double>(pal.size()));
    return std::clamp(avg, 20.0f, 128.0f);
}

void dither_and_map(const ImageRGBA& src,
                    const std::vector<ColorRGBA>& palette,
                    const ProcessOptions& opts,
                    ImageRGBA& out_rgba,
                    std::vector<uint8_t>& out_indexed) {
    const int w = src.width;
    const int h = src.height;
    out_rgba.width = w;
    out_rgba.height = h;
    out_rgba.pixels.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4, 0);
    out_indexed.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    if (w <= 0 || h <= 0 || palette.empty()) return;

    const std::vector<PaletteEntry> pal = prepare_palette(palette);
    const uint8_t alpha_thresh = opts.adjust.alpha_threshold;
    const float strength = std::clamp(opts.dither_strength, 0.0f, 1.5f);

    if (opts.dither == DitherMode::None || strength <= 1e-4f || is_ordered_dither(opts.dither)) {
        const bool use_ordered = is_ordered_dither(opts.dither) && strength > 1e-4f;
        const float spread = use_ordered ? (estimate_palette_spread(pal) * strength) : 0.0f;

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                const uint8_t* p = &src.pixels[idx * 4];
                if (p[3] < alpha_thresh) {
                    out_indexed[idx] = 0;
                    continue;
                }
                float r = static_cast<float>(p[0]);
                float g = static_cast<float>(p[1]);
                float b = static_cast<float>(p[2]);
                if (use_ordered) {
                    float t = ordered_threshold(opts.dither, x, y) * spread;
                    r += t;
                    g += t;
                    b += t;
                }
                int best = find_nearest_palette_index(r, g, b, pal, opts.metric);
                out_indexed[idx] = static_cast<uint8_t>(best & 0xFF);
                const ColorRGBA& c = pal[best].rgba;
                out_rgba.pixels[idx * 4 + 0] = c.r;
                out_rgba.pixels[idx * 4 + 1] = c.g;
                out_rgba.pixels[idx * 4 + 2] = c.b;
                out_rgba.pixels[idx * 4 + 3] = 255;
            }
        }
        return;
    }

    // Error-diffusion dithering with serpentine scan
    struct ErrTap { int dx; int dy; float w; };
    std::vector<ErrTap> taps;
    switch (opts.dither) {
        case DitherMode::Atkinson:
            taps = {
                { 1, 0, 1.0f / 8.0f }, { 2, 0, 1.0f / 8.0f },
                {-1, 1, 1.0f / 8.0f }, { 0, 1, 1.0f / 8.0f }, { 1, 1, 1.0f / 8.0f },
                { 0, 2, 1.0f / 8.0f }
            };
            break;
        case DitherMode::SierraLite:
            taps = {
                { 1, 0, 2.0f / 4.0f },
                {-1, 1, 1.0f / 4.0f }, { 0, 1, 1.0f / 4.0f }
            };
            break;
        case DitherMode::Stucki:
            taps = {
                { 1, 0, 8.0f / 42.0f }, { 2, 0, 4.0f / 42.0f },
                {-2, 1, 2.0f / 42.0f }, {-1, 1, 4.0f / 42.0f }, { 0, 1, 8.0f / 42.0f }, { 1, 1, 4.0f / 42.0f }, { 2, 1, 2.0f / 42.0f },
                {-2, 2, 1.0f / 42.0f }, {-1, 2, 2.0f / 42.0f }, { 0, 2, 4.0f / 42.0f }, { 1, 2, 2.0f / 42.0f }, { 2, 2, 1.0f / 42.0f }
            };
            break;
        case DitherMode::FloydSteinberg:
        default:
            taps = {
                { 1, 0, 7.0f / 16.0f },
                {-1, 1, 3.0f / 16.0f }, { 0, 1, 5.0f / 16.0f }, { 1, 1, 1.0f / 16.0f }
            };
            break;
    }

    // Working float RGB buffer
    std::vector<float> buf(static_cast<size_t>(w) * static_cast<size_t>(h) * 3);
    for (int i = 0; i < w * h; ++i) {
        buf[i * 3 + 0] = static_cast<float>(src.pixels[i * 4 + 0]);
        buf[i * 3 + 1] = static_cast<float>(src.pixels[i * 4 + 1]);
        buf[i * 3 + 2] = static_cast<float>(src.pixels[i * 4 + 2]);
    }

    for (int y = 0; y < h; ++y) {
        const bool rtl = (y & 1) != 0;
        const int x_start = rtl ? (w - 1) : 0;
        const int x_end   = rtl ? -1 : w;
        const int x_step  = rtl ? -1 : 1;

        for (int x = x_start; x != x_end; x += x_step) {
            size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (src.pixels[idx * 4 + 3] < alpha_thresh) {
                out_indexed[idx] = 0;
                continue;
            }

            float r = buf[idx * 3 + 0];
            float g = buf[idx * 3 + 1];
            float b = buf[idx * 3 + 2];

            int best = find_nearest_palette_index(r, g, b, pal, opts.metric);
            const ColorRGBA& c = pal[best].rgba;

            out_indexed[idx] = static_cast<uint8_t>(best & 0xFF);
            out_rgba.pixels[idx * 4 + 0] = c.r;
            out_rgba.pixels[idx * 4 + 1] = c.g;
            out_rgba.pixels[idx * 4 + 2] = c.b;
            out_rgba.pixels[idx * 4 + 3] = 255;

            float er = (r - static_cast<float>(c.r)) * strength;
            float eg = (g - static_cast<float>(c.g)) * strength;
            float eb = (b - static_cast<float>(c.b)) * strength;

            // Clamp runaway error to prevent color ringing on small palettes
            er = std::clamp(er, -160.0f, 160.0f);
            eg = std::clamp(eg, -160.0f, 160.0f);
            eb = std::clamp(eb, -160.0f, 160.0f);

            for (const auto& tap : taps) {
                int nx = x + (rtl ? -tap.dx : tap.dx);
                int ny = y + tap.dy;
                if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                size_t nidx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                if (src.pixels[nidx * 4 + 3] < alpha_thresh) continue;
                buf[nidx * 3 + 0] += er * tap.w;
                buf[nidx * 3 + 1] += eg * tap.w;
                buf[nidx * 3 + 2] += eb * tap.w;
            }
        }
    }
}

} // namespace detail
} // namespace bitsmap

// --- src/core/processor.cpp ---
namespace bitsmap {
namespace detail {

static ImageRGBA gaussian_blur_rgba(const ImageRGBA& src, float radius) {
    if (src.empty() || radius <= 0.05f) return src;
    const int w = src.width;
    const int h = src.height;
    int r = std::clamp(static_cast<int>(std::ceil(radius * 2.5f)), 1, 16);
    float sigma = std::max(0.25f, radius);

    std::vector<float> weights(static_cast<size_t>(r * 2 + 1));
    float wsum = 0.0f;
    for (int i = -r; i <= r; ++i) {
        float v = std::exp(-static_cast<float>(i * i) / (2.0f * sigma * sigma));
        weights[static_cast<size_t>(i + r)] = v;
        wsum += v;
    }
    for (float& v : weights) v /= wsum;

    std::vector<float> tmp(static_cast<size_t>(w) * static_cast<size_t>(h) * 4, 0.0f);
    // Horizontal pass
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float sr = 0, sg = 0, sb = 0, sa = 0;
            for (int k = -r; k <= r; ++k) {
                int sx = std::clamp(x + k, 0, w - 1);
                const uint8_t* p = &src.pixels[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(sx)) * 4];
                float wk = weights[static_cast<size_t>(k + r)];
                sr += p[0] * wk;
                sg += p[1] * wk;
                sb += p[2] * wk;
                sa += p[3] * wk;
            }
            size_t dst = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
            tmp[dst + 0] = sr;
            tmp[dst + 1] = sg;
            tmp[dst + 2] = sb;
            tmp[dst + 3] = sa;
        }
    }

    // Vertical pass
    ImageRGBA out;
    out.width = w;
    out.height = h;
    out.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float sr = 0, sg = 0, sb = 0, sa = 0;
            for (int k = -r; k <= r; ++k) {
                int sy = std::clamp(y + k, 0, h - 1);
                const float* p = &tmp[(static_cast<size_t>(sy) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4];
                float wk = weights[static_cast<size_t>(k + r)];
                sr += p[0] * wk;
                sg += p[1] * wk;
                sb += p[2] * wk;
                sa += p[3] * wk;
            }
            size_t dst = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
            out.pixels[dst + 0] = float_to_u8(sr / 255.0f);
            out.pixels[dst + 1] = float_to_u8(sg / 255.0f);
            out.pixels[dst + 2] = float_to_u8(sb / 255.0f);
            out.pixels[dst + 3] = float_to_u8(sa / 255.0f);
        }
    }
    return out;
}

static void apply_pre_adjustments(ImageRGBA& img, const AdjustOptions& adj) {
    if (img.empty()) return;

    if (adj.blur > 0.05f) {
        img = gaussian_blur_rgba(img, adj.blur);
    }

    if (adj.sharpen > 0.01f) {
        ImageRGBA blurred = gaussian_blur_rgba(img, 1.0f);
        const float amt = std::clamp(adj.sharpen, 0.0f, 3.0f);
        for (size_t i = 0; i < img.pixels.size(); i += 4) {
            for (int c = 0; c < 3; ++c) {
                float orig = static_cast<float>(img.pixels[i + c]);
                float blr  = static_cast<float>(blurred.pixels[i + c]);
                float v = orig + amt * (orig - blr);
                img.pixels[i + c] = float_to_u8(v / 255.0f);
            }
        }
    }

    if (adj.edge_darken > 0.01f) {
        // Dark-only valley/edge emphasis in Oklab: deepens the dark side of high-contrast
        // boundaries and thin dark strokes without introducing bright halos.
        ImageRGBA blurred = gaussian_blur_rgba(img, 1.2f);
        const float amt = std::clamp(adj.edge_darken, 0.0f, 2.0f);
        for (size_t i = 0; i < img.pixels.size(); i += 4) {
            if (img.pixels[i + 3] < adj.alpha_threshold) continue;
            Oklab lab_orig = srgb_to_oklab({ img.pixels[i + 0], img.pixels[i + 1], img.pixels[i + 2], 255 });
            Oklab lab_blur = srgb_to_oklab({ blurred.pixels[i + 0], blurred.pixels[i + 1], blurred.pixels[i + 2], 255 });
            float valley = lab_blur.L - lab_orig.L;
            if (valley > 0.02f) {
                float d = valley - 0.02f;
                lab_orig.L = std::max(0.0f, lab_orig.L - amt * d * 1.8f);
                lab_orig.b -= amt * d * 0.06f; // subtle cool shift into shadow
                ColorRGBA out = oklab_to_srgb(lab_orig, img.pixels[i + 3]);
                img.pixels[i + 0] = out.r;
                img.pixels[i + 1] = out.g;
                img.pixels[i + 2] = out.b;
            }
        }
    }

    const bool need_color_op =
        std::fabs(adj.brightness) > 1e-4f ||
        std::fabs(adj.contrast - 1.0f) > 1e-4f ||
        std::fabs(adj.saturation - 1.0f) > 1e-4f ||
        std::fabs(adj.gamma - 1.0f) > 1e-4f ||
        std::fabs(adj.hue_shift) > 1e-3f;

    const float inv_gamma = 1.0f / std::clamp(adj.gamma, 0.1f, 5.0f);
    const float hue_rad = adj.hue_shift * (kPi / 180.0f);
    const float cos_h = std::cos(hue_rad);
    const float sin_h = std::sin(hue_rad);

    for (size_t i = 0; i < img.pixels.size(); i += 4) {
        if (img.pixels[i + 3] < adj.alpha_threshold) {
            img.pixels[i + 3] = 0;
            continue;
        }
        img.pixels[i + 3] = 255;

        if (!need_color_op) continue;

        float r = static_cast<float>(img.pixels[i + 0]) / 255.0f;
        float g = static_cast<float>(img.pixels[i + 1]) / 255.0f;
        float b = static_cast<float>(img.pixels[i + 2]) / 255.0f;

        // Brightness & contrast
        r = (r - 0.5f) * adj.contrast + 0.5f + adj.brightness;
        g = (g - 0.5f) * adj.contrast + 0.5f + adj.brightness;
        b = (b - 0.5f) * adj.contrast + 0.5f + adj.brightness;

        // Gamma
        r = std::pow(clamp01(r), inv_gamma);
        g = std::pow(clamp01(g), inv_gamma);
        b = std::pow(clamp01(b), inv_gamma);

        // Saturation & hue shift in Oklab (perceptually preserves lightness)
        if (std::fabs(adj.saturation - 1.0f) > 1e-4f || std::fabs(adj.hue_shift) > 1e-3f) {
            Oklab lab = linear_to_oklab({ srgb_to_linear_f(r), srgb_to_linear_f(g), srgb_to_linear_f(b) });
            float a2 = (lab.a * cos_h - lab.b * sin_h) * adj.saturation;
            float b2 = (lab.a * sin_h + lab.b * cos_h) * adj.saturation;
            lab.a = a2;
            lab.b = b2;
            ColorRGBA out = oklab_to_srgb(lab, 255);
            img.pixels[i + 0] = out.r;
            img.pixels[i + 1] = out.g;
            img.pixels[i + 2] = out.b;
        } else {
            img.pixels[i + 0] = float_to_u8(r);
            img.pixels[i + 1] = float_to_u8(g);
            img.pixels[i + 2] = float_to_u8(b);
        }
    }
}

static ImageRGBA render_procedural_gradient(SourceMode mode, const GradientOptions& g) {
    const int w = std::clamp(g.width, 1, 4096);
    const int h = std::clamp(g.height, 1, 4096);
    ImageRGBA out;
    out.width = w;
    out.height = h;
    out.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);

    std::vector<GradientStop> stops = g.stops;
    if (stops.empty()) {
        stops = {
            { { 29, 43, 83, 255 }, 0.0f },
            { { 255, 119, 168, 255 }, 0.5f },
            { { 255, 236, 39, 255 }, 1.0f }
        };
    }
    std::sort(stops.begin(), stops.end(), [](const GradientStop& a, const GradientStop& b) {
        return a.position < b.position;
    });

    std::vector<Oklab> stop_labs;
    stop_labs.reserve(stops.size());
    for (const auto& s : stops) {
        stop_labs.push_back(srgb_to_oklab(s.color));
    }

    auto sample_stop = [&](float t) -> ColorRGBA {
        t = clamp01(t);
        if (stops.size() == 1 || t <= stops.front().position) return stops.front().color;
        if (t >= stops.back().position) return stops.back().color;
        for (size_t i = 0; i + 1 < stops.size(); ++i) {
            if (t >= stops[i].position && t <= stops[i + 1].position) {
                float span = stops[i + 1].position - stops[i].position;
                float u = (span > 1e-6f) ? ((t - stops[i].position) / span) : 0.0f;
                Oklab lab{
                    stop_labs[i].L + (stop_labs[i + 1].L - stop_labs[i].L) * u,
                    stop_labs[i].a + (stop_labs[i + 1].a - stop_labs[i].a) * u,
                    stop_labs[i].b + (stop_labs[i + 1].b - stop_labs[i].b) * u
                };
                uint8_t a = float_to_u8((stops[i].color.a * (1.0f - u) + stops[i + 1].color.a * u) / 255.0f);
                return oklab_to_srgb(lab, a);
            }
        }
        return stops.back().color;
    };

    const float rad = g.angle_deg * (kPi / 180.0f);
    const float dx = std::cos(rad);
    const float dy = std::sin(rad);

    for (int y = 0; y < h; ++y) {
        float ny = (h > 1) ? (static_cast<float>(y) / static_cast<float>(h - 1)) : 0.5f;
        for (int x = 0; x < w; ++x) {
            float nx = (w > 1) ? (static_cast<float>(x) / static_cast<float>(w - 1)) : 0.5f;
            float t = 0.0f;
            if (mode == SourceMode::RadialGradient) {
                float rx = (nx - 0.5f) * 2.0f;
                float ry = (ny - 0.5f) * 2.0f;
                t = std::sqrt(rx * rx + ry * ry);
            } else {
                // Project centered UV onto gradient direction, normalized to [0..1]
                float cx = nx - 0.5f;
                float cy = ny - 0.5f;
                float max_proj = 0.5f * (std::fabs(dx) + std::fabs(dy));
                t = 0.5f + (cx * dx + cy * dy) / std::max(1e-5f, 2.0f * max_proj);
            }
            ColorRGBA c = sample_stop(t);
            size_t dst = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
            out.pixels[dst + 0] = c.r;
            out.pixels[dst + 1] = c.g;
            out.pixels[dst + 2] = c.b;
            out.pixels[dst + 3] = c.a;
        }
    }
    return out;
}

static void compute_target_dims(int src_w, int src_h, const ProcessOptions& opts, int& out_w, int& out_h) {
    if (opts.target_w > 0 && opts.target_h > 0) {
        out_w = opts.target_w;
        out_h = opts.target_h;
    } else if (opts.target_w > 0) {
        out_w = opts.target_w;
        out_h = std::max(1, static_cast<int>(std::lround(static_cast<double>(src_h) * out_w / src_w)));
    } else if (opts.target_h > 0) {
        out_h = opts.target_h;
        out_w = std::max(1, static_cast<int>(std::lround(static_cast<double>(src_w) * out_h / src_h)));
    } else {
        int ps = std::max(1, opts.pixel_size);
        out_w = std::max(1, (src_w + ps / 2) / ps);
        out_h = std::max(1, (src_h + ps / 2) / ps);
    }
    out_w = std::clamp(out_w, 1, 4096);
    out_h = std::clamp(out_h, 1, 4096);
}

static inline float fast_perceptual_L(uint8_t r, uint8_t g, uint8_t b) {
    float y = 0.2126f * srgb_to_linear_u8(r) +
              0.7152f * srgb_to_linear_u8(g) +
              0.0722f * srgb_to_linear_u8(b);
    return std::cbrtf(y > 0.0f ? y : 0.0f);
}

static ImageRGBA resample_standard(const ImageRGBA& src,
                                   int out_w, int out_h,
                                   SamplingMode mode,
                                   float x_offset, float y_offset,
                                   float dark_preserve,
                                   uint8_t alpha_threshold) {
    if (out_w == src.width && out_h == src.height &&
        std::fabs(x_offset) < 1e-4f && std::fabs(y_offset) < 1e-4f) {
        return src;
    }

    ImageRGBA out;
    out.width = out_w;
    out.height = out_h;
    out.pixels.resize(static_cast<size_t>(out_w) * static_cast<size_t>(out_h) * 4, 0);

    const float sx_scale = static_cast<float>(src.width) / static_cast<float>(out_w);
    const float sy_scale = static_cast<float>(src.height) / static_cast<float>(out_h);
    const float x_off_px = std::clamp(x_offset, -0.5f, 0.5f) * sx_scale;
    const float y_off_px = std::clamp(y_offset, -0.5f, 0.5f) * sy_scale;
    const float dp = std::clamp(dark_preserve, 0.0f, 1.0f);

    for (int gy = 0; gy < out_h; ++gy) {
        for (int gx = 0; gx < out_w; ++gx) {
            size_t dst = (static_cast<size_t>(gy) * static_cast<size_t>(out_w) + static_cast<size_t>(gx)) * 4;

            int x0 = std::clamp(static_cast<int>(std::floor(gx * sx_scale + x_off_px)), 0, src.width - 1);
            int y0 = std::clamp(static_cast<int>(std::floor(gy * sy_scale + y_off_px)), 0, src.height - 1);
            int x1 = std::clamp(static_cast<int>(std::ceil((gx + 1) * sx_scale + x_off_px)), x0 + 1, src.width);
            int y1 = std::clamp(static_cast<int>(std::ceil((gy + 1) * sy_scale + y_off_px)), y0 + 1, src.height);

            if (mode == SamplingMode::Nearest) {
                int sx = std::clamp(static_cast<int>(std::floor((gx + 0.5f) * sx_scale + x_off_px)), 0, src.width - 1);
                int sy = std::clamp(static_cast<int>(std::floor((gy + 0.5f) * sy_scale + y_off_px)), 0, src.height - 1);
                const uint8_t* p = &src.pixels[(static_cast<size_t>(sy) * static_cast<size_t>(src.width) + static_cast<size_t>(sx)) * 4];
                if (dp > 1e-3f && p[3] >= alpha_threshold) {
                    float sum_L = 0.0f;
                    float min_L = 2.0f;
                    int opaque_cnt = 0;
                    const uint8_t* darkest_p = p;
                    for (int y = y0; y < y1; ++y) {
                        for (int x = x0; x < x1; ++x) {
                            const uint8_t* cp = &src.pixels[(static_cast<size_t>(y) * static_cast<size_t>(src.width) + static_cast<size_t>(x)) * 4];
                            if (cp[3] < alpha_threshold) continue;
                            float L = fast_perceptual_L(cp[0], cp[1], cp[2]);
                            sum_L += L;
                            ++opaque_cnt;
                            if (L < min_L) {
                                min_L = L;
                                darkest_p = cp;
                            }
                        }
                    }
                    if (opaque_cnt > 1) {
                        float mean_L = sum_L / static_cast<float>(opaque_cnt);
                        float dip_thresh = 0.08f + 0.22f * (1.0f - dp);
                        if (mean_L - min_L > dip_thresh) {
                            p = darkest_p;
                        }
                    }
                }
                out.pixels[dst + 0] = p[0];
                out.pixels[dst + 1] = p[1];
                out.pixels[dst + 2] = p[2];
                out.pixels[dst + 3] = (p[3] >= alpha_threshold) ? 255 : 0;
                continue;
            }

            if (mode == SamplingMode::BoxArea) {
                if (dp <= 1e-3f) {
                    float sr = 0, sg = 0, sb = 0;
                    int opaque_cnt = 0;
                    int total_cnt = 0;
                    for (int y = y0; y < y1; ++y) {
                        for (int x = x0; x < x1; ++x) {
                            const uint8_t* p = &src.pixels[(static_cast<size_t>(y) * static_cast<size_t>(src.width) + static_cast<size_t>(x)) * 4];
                            ++total_cnt;
                            if (p[3] < alpha_threshold) continue;
                            ++opaque_cnt;
                            sr += srgb_to_linear_u8(p[0]);
                            sg += srgb_to_linear_u8(p[1]);
                            sb += srgb_to_linear_u8(p[2]);
                        }
                    }
                    if (opaque_cnt * 2 < total_cnt || opaque_cnt == 0) {
                        out.pixels[dst + 3] = 0;
                    } else {
                        float inv = 1.0f / static_cast<float>(opaque_cnt);
                        ColorRGBA c = linear_to_srgb({ sr * inv, sg * inv, sb * inv }, 255);
                        out.pixels[dst + 0] = c.r;
                        out.pixels[dst + 1] = c.g;
                        out.pixels[dst + 2] = c.b;
                        out.pixels[dst + 3] = 255;
                    }
                } else {
                    struct CellPx { float lr, lg, lb, L; };
                    std::vector<CellPx> list;
                    list.reserve(static_cast<size_t>((x1 - x0) * (y1 - y0)));
                    int total_cnt = 0;
                    float sum_L = 0.0f;
                    for (int y = y0; y < y1; ++y) {
                        for (int x = x0; x < x1; ++x) {
                            const uint8_t* p = &src.pixels[(static_cast<size_t>(y) * static_cast<size_t>(src.width) + static_cast<size_t>(x)) * 4];
                            ++total_cnt;
                            if (p[3] < alpha_threshold) continue;
                            float lr = srgb_to_linear_u8(p[0]);
                            float lg = srgb_to_linear_u8(p[1]);
                            float lb = srgb_to_linear_u8(p[2]);
                            float lum = 0.2126f * lr + 0.7152f * lg + 0.0722f * lb;
                            float L = std::cbrtf(lum > 0.0f ? lum : 0.0f);
                            sum_L += L;
                            list.push_back({ lr, lg, lb, L });
                        }
                    }
                    if (list.empty() || static_cast<int>(list.size()) * 2 < total_cnt) {
                        out.pixels[dst + 3] = 0;
                    } else {
                        float mean_L = sum_L / static_cast<float>(list.size());
                        float sr = 0, sg = 0, sb = 0, sw = 0;
                        for (const auto& px : list) {
                            float deficit = std::max(0.0f, mean_L - px.L);
                            float w = (deficit > 0.05f) ? std::exp(dp * 9.0f * (deficit - 0.05f)) : 1.0f;
                            sr += px.lr * w;
                            sg += px.lg * w;
                            sb += px.lb * w;
                            sw += w;
                        }
                        float inv = 1.0f / std::max(1e-6f, sw);
                        ColorRGBA c = linear_to_srgb({ sr * inv, sg * inv, sb * inv }, 255);
                        out.pixels[dst + 0] = c.r;
                        out.pixels[dst + 1] = c.g;
                        out.pixels[dst + 2] = c.b;
                        out.pixels[dst + 3] = 255;
                    }
                }
            } else {
                // ClusterMode: dominant color bin in cell to preserve hard sprite outlines
                struct BinPx { ColorRGBA rgb; uint16_t bin; float L; float w; };
                std::vector<BinPx> list;
                list.reserve(static_cast<size_t>((x1 - x0) * (y1 - y0)));
                int total_cnt = 0;
                float sum_L = 0.0f;
                for (int y = y0; y < y1; ++y) {
                    for (int x = x0; x < x1; ++x) {
                        const uint8_t* p = &src.pixels[(static_cast<size_t>(y) * static_cast<size_t>(src.width) + static_cast<size_t>(x)) * 4];
                        ++total_cnt;
                        if (p[3] < alpha_threshold) continue;
                        ColorRGBA c{ p[0], p[1], p[2], 255 };
                        uint16_t bin = static_cast<uint16_t>(((c.r >> 4) << 8) | ((c.g >> 4) << 4) | (c.b >> 4));
                        float L = (dp > 1e-3f) ? fast_perceptual_L(c.r, c.g, c.b) : 0.0f;
                        sum_L += L;
                        list.push_back({ c, bin, L, 1.0f });
                    }
                }
                if (list.empty() || static_cast<int>(list.size()) * 2 < total_cnt) {
                    out.pixels[dst + 3] = 0;
                } else {
                    if (dp > 1e-3f) {
                        float mean_L = sum_L / static_cast<float>(list.size());
                        for (auto& bp : list) {
                            float deficit = std::max(0.0f, mean_L - bp.L);
                            bp.w = (deficit > 0.05f) ? std::exp(dp * 9.0f * (deficit - 0.05f)) : 1.0f;
                        }
                    }
                    uint16_t best_bin = list[0].bin;
                    float best_weight = -1.0f;
                    for (size_t i = 0; i < list.size(); ++i) {
                        float wsum = 0.0f;
                        for (size_t j = 0; j < list.size(); ++j) {
                            if (list[j].bin == list[i].bin) wsum += list[j].w;
                        }
                        if (wsum > best_weight) {
                            best_weight = wsum;
                            best_bin = list[i].bin;
                        }
                    }
                    float sr = 0, sg = 0, sb = 0, sw = 0;
                    for (const auto& bp : list) {
                        if (bp.bin == best_bin) {
                            sr += bp.rgb.r * bp.w;
                            sg += bp.rgb.g * bp.w;
                            sb += bp.rgb.b * bp.w;
                            sw += bp.w;
                        }
                    }
                    float inv = 1.0f / std::max(1e-6f, sw);
                    out.pixels[dst + 0] = float_to_u8((sr * inv) / 255.0f);
                    out.pixels[dst + 1] = float_to_u8((sg * inv) / 255.0f);
                    out.pixels[dst + 2] = float_to_u8((sb * inv) / 255.0f);
                    out.pixels[dst + 3] = 255;
                }
            }
        }
    }
    return out;
}

static int ensure_outline_color_in_palette(std::vector<ColorRGBA>& palette, ColorRGBA outline_color) {
    for (int i = 0; i < static_cast<int>(palette.size()); ++i) {
        if (palette[i].r == outline_color.r &&
            palette[i].g == outline_color.g &&
            palette[i].b == outline_color.b) {
            return i;
        }
    }
    if (palette.size() < 256) {
        int idx = static_cast<int>(palette.size());
        palette.push_back({ outline_color.r, outline_color.g, outline_color.b, 255 });
        return idx;
    }
    return 0;
}

static int find_selout_palette_index(Oklab base_lab,
                                     float max_L,
                                     const std::vector<PaletteEntry>& pal) {
    if (pal.empty()) return 0;
    // Target a darker, subtly cooler shadow shade (classic pixel-art hue shifting)
    Oklab target{
        std::max(0.04f, base_lab.L * 0.42f - 0.10f),
        base_lab.a * 0.90f,
        base_lab.b * 0.90f - 0.025f
    };

    int best_darker = -1;
    float best_darker_d = std::numeric_limits<float>::max();
    int darkest_idx = 0;
    float darkest_L = pal[0].lab.L;
    float darkest_d = oklab_dist_sq(target, pal[0].lab);

    for (int i = 0; i < static_cast<int>(pal.size()); ++i) {
        float d = oklab_dist_sq(target, pal[i].lab);
        if (pal[i].lab.L < max_L - 0.04f) {
            if (d < best_darker_d) {
                best_darker_d = d;
                best_darker = i;
            }
        }
        if (pal[i].lab.L < darkest_L - 1e-4f ||
            (std::fabs(pal[i].lab.L - darkest_L) <= 1e-4f && d < darkest_d)) {
            darkest_L = pal[i].lab.L;
            darkest_d = d;
            darkest_idx = i;
        }
    }
    return (best_darker >= 0) ? best_darker : darkest_idx;
}

static void apply_outline(ImageRGBA& img,
                          const ImageRGBA& gridded,
                          std::vector<uint8_t>& indexed,
                          std::vector<ColorRGBA>& palette,
                          OutlineMode mode,
                          ColorRGBA outline_color,
                          float threshold) {
    const int w = img.width;
    const int h = img.height;
    if (w <= 0 || h <= 0) return;

    const size_t n_px = static_cast<size_t>(w) * static_cast<size_t>(h);
    const std::vector<PaletteEntry> pal_entries = prepare_palette(palette);

    // Precompute Oklab on the pre-dithered gridded image so dither patterns don't create false edges
    std::vector<Oklab> grid_lab;
    std::vector<uint8_t> orig_opaque(n_px, 0);
    for (size_t i = 0; i < n_px; ++i) {
        orig_opaque[i] = (img.pixels[i * 4 + 3] > 0) ? 1 : 0;
    }

    const bool need_lab = (mode == OutlineMode::Edge || mode == OutlineMode::SelOut);
    if (need_lab && gridded.width == w && gridded.height == h) {
        grid_lab.resize(n_px);
        for (size_t i = 0; i < n_px; ++i) {
            const uint8_t* p = &gridded.pixels[i * 4];
            grid_lab[i] = srgb_to_oklab({ p[0], p[1], p[2], 255 });
        }
    }

    int flat_outline_idx = -1;
    auto paint_flat = [&](size_t idx) {
        if (flat_outline_idx < 0) {
            flat_outline_idx = ensure_outline_color_in_palette(palette, outline_color);
        }
        img.pixels[idx * 4 + 0] = outline_color.r;
        img.pixels[idx * 4 + 1] = outline_color.g;
        img.pixels[idx * 4 + 2] = outline_color.b;
        img.pixels[idx * 4 + 3] = 255;
        indexed[idx] = static_cast<uint8_t>(flat_outline_idx & 0xFF);
    };

    auto paint_pal_idx = [&](size_t idx, int p_idx) {
        const ColorRGBA& c = palette[static_cast<size_t>(p_idx)];
        img.pixels[idx * 4 + 0] = c.r;
        img.pixels[idx * 4 + 1] = c.g;
        img.pixels[idx * 4 + 2] = c.b;
        img.pixels[idx * 4 + 3] = 255;
        indexed[idx] = static_cast<uint8_t>(p_idx & 0xFF);
    };

    // Pass 1: Alpha-silhouette outline (transparent pixels adjacent to opaque sprite pixels)
    std::vector<uint8_t> alpha_mask(n_px, 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (orig_opaque[idx]) continue;
            bool adj = false;
            if (x > 0     && orig_opaque[idx - 1]) adj = true;
            if (x + 1 < w && orig_opaque[idx + 1]) adj = true;
            if (y > 0     && orig_opaque[idx - w]) adj = true;
            if (y + 1 < h && orig_opaque[idx + w]) adj = true;
            if (adj) alpha_mask[idx] = 1;
        }
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (!alpha_mask[idx]) continue;
            if (mode == OutlineMode::SelOut && !grid_lab.empty() && !pal_entries.empty()) {
                Oklab avg{ 0.0f, 0.0f, 0.0f };
                int cnt = 0;
                auto accum = [&](size_t n_idx) {
                    if (!orig_opaque[n_idx]) return;
                    avg.L += grid_lab[n_idx].L;
                    avg.a += grid_lab[n_idx].a;
                    avg.b += grid_lab[n_idx].b;
                    ++cnt;
                };
                if (x > 0)     accum(idx - 1);
                if (x + 1 < w) accum(idx + 1);
                if (y > 0)     accum(idx - w);
                if (y + 1 < h) accum(idx + w);
                if (cnt > 0) {
                    avg.L /= static_cast<float>(cnt);
                    avg.a /= static_cast<float>(cnt);
                    avg.b /= static_cast<float>(cnt);
                }
                int p_idx = find_selout_palette_index(avg, avg.L, pal_entries);
                paint_pal_idx(idx, p_idx);
            } else {
                paint_flat(idx);
            }
        }
    }

    // Pass 2: Internal perceptual edge outline (for opaque scenes & internal sprite contours)
    if ((mode == OutlineMode::Edge || mode == OutlineMode::SelOut) && !grid_lab.empty()) {
        const float thresh = std::clamp(threshold, 0.04f, 0.80f);
        const float thresh_sq = thresh * thresh;
        std::vector<uint8_t> edge_mask(n_px, 0);
        std::vector<Oklab> neighbor_lab(n_px);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                if (!orig_opaque[idx]) continue;
                const Oklab& lp = grid_lab[idx];
                float best_d_sq = 0.0f;
                Oklab best_nb = lp;

                auto check_nb = [&](size_t n_idx) {
                    if (!orig_opaque[n_idx]) return;
                    const Oklab& lq = grid_lab[n_idx];
                    float d_sq = oklab_dist_sq(lp, lq);
                    if (d_sq < thresh_sq) return;
                    // Paint only the darker side of each boundary for a crisp 1px line
                    bool is_darker = (lp.L < lq.L - 1e-4f) ||
                                     (std::fabs(lp.L - lq.L) <= 1e-4f && idx < n_idx);
                    if (is_darker && d_sq > best_d_sq) {
                        best_d_sq = d_sq;
                        best_nb = lq;
                    }
                };

                if (x > 0)     check_nb(idx - 1);
                if (x + 1 < w) check_nb(idx + 1);
                if (y > 0)     check_nb(idx - w);
                if (y + 1 < h) check_nb(idx + w);

                if (best_d_sq >= thresh_sq) {
                    edge_mask[idx] = 1;
                    neighbor_lab[idx] = best_nb;
                }
            }
        }

        for (size_t idx = 0; idx < n_px; ++idx) {
            if (!edge_mask[idx]) continue;
            if (mode == OutlineMode::SelOut && !pal_entries.empty()) {
                // Blend chroma slightly with the brighter framed neighbor for cohesive Sel-Out tinting
                const Oklab& lp = grid_lab[idx];
                const Oklab& lq = neighbor_lab[idx];
                Oklab base{
                    lp.L,
                    lp.a * 0.65f + lq.a * 0.35f,
                    lp.b * 0.65f + lq.b * 0.35f
                };
                float mapped_L = pal_entries[std::min<size_t>(indexed[idx], pal_entries.size() - 1)].lab.L;
                int p_idx = find_selout_palette_index(base, std::min(mapped_L, lp.L + 0.05f), pal_entries);
                paint_pal_idx(idx, p_idx);
            } else {
                paint_flat(idx);
            }
        }
    }
}

static ImageRGBA upscale_nearest_integer(const ImageRGBA& src, int scale) {
    if (scale <= 1 || src.empty()) return src;
    ImageRGBA out;
    out.width = src.width * scale;
    out.height = src.height * scale;
    out.pixels.resize(static_cast<size_t>(out.width) * static_cast<size_t>(out.height) * 4);
    for (int y = 0; y < out.height; ++y) {
        int sy = y / scale;
        for (int x = 0; x < out.width; ++x) {
            int sx = x / scale;
            const uint8_t* sp = &src.pixels[(static_cast<size_t>(sy) * static_cast<size_t>(src.width) + static_cast<size_t>(sx)) * 4];
            uint8_t* dp = &out.pixels[(static_cast<size_t>(y) * static_cast<size_t>(out.width) + static_cast<size_t>(x)) * 4];
            dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2]; dp[3] = sp[3];
        }
    }
    return out;
}

static ProcessResult run_pipeline(ImageRGBA working, const ProcessOptions& opts, bool skip_resample) {
    ProcessResult res{};
    if (working.empty()) {
        res.ok = false;
        res.error = "Empty input image.";
        return res;
    }

    // Stage 2: Pre-adjustments
    apply_pre_adjustments(working, opts.adjust);

    // Stage 3: Resample or AI Grid Snap
    ImageRGBA gridded;
    if (skip_resample) {
        gridded = std::move(working);
        res.detected_cell_x = 1.0f;
        res.detected_cell_y = 1.0f;
    } else if (opts.sampling == SamplingMode::AutoGridSnap) {
        GridSnapResult gsr = resample_auto_grid_snap(working, opts.grid_snap, opts.adjust.alpha_threshold);
        gridded = std::move(gsr.image);
        res.detected_cell_x = gsr.cell_x;
        res.detected_cell_y = gsr.cell_y;
    } else {
        int out_w = 0, out_h = 0;
        compute_target_dims(working.width, working.height, opts, out_w, out_h);
        gridded = resample_standard(
            working, out_w, out_h,
            opts.sampling, opts.x_offset, opts.y_offset,
            opts.dark_preserve,
            opts.adjust.alpha_threshold
        );
        res.detected_cell_x = static_cast<float>(working.width) / static_cast<float>(out_w);
        res.detected_cell_y = static_cast<float>(working.height) / static_cast<float>(out_h);
    }

    res.grid_w = gridded.width;
    res.grid_h = gridded.height;

    // Stage 4: Resolve palette
    switch (opts.palette_mode) {
        case PaletteMode::Builtin:
            res.palette = get_builtin_palette(opts.builtin_palette);
            break;
        case PaletteMode::Custom:
            res.palette = opts.custom_palette;
            if (res.palette.empty()) {
                res.palette = quantize_oklab_kmeans(gridded, opts.max_colors, opts.adjust.alpha_threshold);
            }
            break;
        case PaletteMode::AutoMedianCut:
            res.palette = quantize_median_cut(gridded, opts.max_colors, opts.adjust.alpha_threshold);
            break;
        case PaletteMode::AutoOklab:
        default:
            res.palette = quantize_oklab_kmeans(gridded, opts.max_colors, opts.adjust.alpha_threshold);
            break;
    }

    if (res.palette.empty()) {
        res.palette = { { 0, 0, 0, 255 }, { 255, 255, 255, 255 } };
    }

    // Stage 5: Dither & map
    ImageRGBA mapped;
    dither_and_map(gridded, res.palette, opts, mapped, res.indexed);

    // Stage 6: Post-FX & Output
    if (opts.add_outline) {
        apply_outline(mapped, gridded, res.indexed, res.palette,
                      opts.outline_mode, opts.outline_color, opts.outline_threshold);
    }

    int scale = std::clamp(opts.export_scale, 1, 32);
    res.output = (scale > 1) ? upscale_nearest_integer(mapped, scale) : std::move(mapped);
    res.ok = true;
    return res;
}

} // namespace detail

ProcessOptions make_process_options(ProcessPreset preset) {
    ProcessOptions opts{};
    switch (preset) {
        case ProcessPreset::AiGridSnap:
            opts.source_mode = SourceMode::Image;
            opts.sampling = SamplingMode::AutoGridSnap;
            opts.palette_mode = PaletteMode::AutoOklab;
            opts.max_colors = 16;
            opts.dither = DitherMode::None;
            opts.dither_strength = 0.0f;
            opts.grid_snap.auto_detect = true;
            opts.grid_snap.min_cell_size = 2;
            opts.grid_snap.max_cell_size = 32;
            opts.grid_snap.snap_tolerance = 0.35f;
            opts.grid_snap.trim_border_mixels = true;
            break;

        case ProcessPreset::GameBoy:
            opts.source_mode = SourceMode::Image;
            opts.sampling = SamplingMode::BoxArea;
            opts.pixel_size = 4;
            opts.palette_mode = PaletteMode::Builtin;
            opts.builtin_palette = BuiltinPalette::GameBoy;
            opts.dither = DitherMode::Bayer4x4;
            opts.dither_strength = 0.85f;
            break;

        case ProcessPreset::OneBitMac:
            opts.source_mode = SourceMode::Image;
            opts.sampling = SamplingMode::BoxArea;
            opts.pixel_size = 3;
            opts.palette_mode = PaletteMode::Builtin;
            opts.builtin_palette = BuiltinPalette::OneBit;
            opts.dither = DitherMode::Atkinson;
            opts.dither_strength = 1.0f;
            break;

        case ProcessPreset::DitherGradient:
            opts.source_mode = SourceMode::LinearGradient;
            opts.palette_mode = PaletteMode::Builtin;
            opts.builtin_palette = BuiltinPalette::PICO8;
            opts.dither = DitherMode::Bayer8x8;
            opts.dither_strength = 0.9f;
            opts.gradient.width = 160;
            opts.gradient.height = 120;
            opts.gradient.angle_deg = 90.0f;
            opts.gradient.stops = {
                { { 29, 43, 83, 255 }, 0.0f },
                { { 126, 37, 83, 255 }, 0.45f },
                { { 255, 163, 0, 255 }, 0.82f },
                { { 255, 236, 39, 255 }, 1.0f }
            };
            break;

        case ProcessPreset::RetroPixel:
        default:
            opts.source_mode = SourceMode::Image;
            opts.sampling = SamplingMode::BoxArea;
            opts.pixel_size = 4;
            opts.palette_mode = PaletteMode::AutoOklab;
            opts.max_colors = 16;
            opts.dither = DitherMode::Bayer4x4;
            opts.dither_strength = 0.65f;
            break;
    }
    return opts;
}

ProcessResult process_rgba(const uint8_t* rgba, int width, int height, const ProcessOptions& opts) {
    if (opts.source_mode != SourceMode::Image) {
        return generate_gradient(opts);
    }
    ProcessResult err{};
    if (!rgba || width <= 0 || height <= 0) {
        err.ok = false;
        err.error = "Invalid input RGBA buffer or dimensions.";
        return err;
    }
    ImageRGBA src;
    src.width = width;
    src.height = height;
    src.pixels.assign(rgba, rgba + static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    return detail::run_pipeline(std::move(src), opts, false);
}

ProcessResult generate_gradient(const ProcessOptions& opts) {
    SourceMode mode = (opts.source_mode == SourceMode::RadialGradient)
        ? SourceMode::RadialGradient
        : SourceMode::LinearGradient;
    ImageRGBA grad = detail::render_procedural_gradient(mode, opts.gradient);
    return detail::run_pipeline(std::move(grad), opts, true);
}

std::string export_c_header(const ProcessResult& res, const std::string& symbol_name) {
    // Sanitize symbol name into a valid C identifier
    std::string sym;
    sym.reserve(symbol_name.size() + 2);
    for (char ch : symbol_name) {
        if (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_') {
            sym.push_back(ch);
        } else {
            sym.push_back('_');
        }
    }
    if (sym.empty() || std::isdigit(static_cast<unsigned char>(sym[0]))) {
        sym.insert(sym.begin(), '_');
    }

    std::ostringstream oss;
    oss << "// Generated by Bitsmap v0.1 — Indexed Pixel Art C/C++ Header\n";
    oss << "#pragma once\n";
    oss << "#include <stdint.h>\n\n";
    oss << "static const int " << sym << "_width = " << res.grid_w << ";\n";
    oss << "static const int " << sym << "_height = " << res.grid_h << ";\n";
    oss << "static const int " << sym << "_palette_count = " << res.palette.size() << ";\n\n";

    // Palette RGB888 (0xRRGGBB)
    static constexpr char kHex[] = "0123456789ABCDEF";
    auto hex_byte = [](uint8_t v) -> std::string {
        std::string s(2, '0');
        s[0] = kHex[(v >> 4) & 0xF];
        s[1] = kHex[v & 0xF];
        return s;
    };

    oss << "static const uint32_t " << sym << "_palette[" << std::max<size_t>(1, res.palette.size()) << "] = {\n";
    for (size_t i = 0; i < res.palette.size(); ++i) {
        const auto& c = res.palette[i];
        oss << "    0x" << hex_byte(c.r) << hex_byte(c.g) << hex_byte(c.b);
        if (i + 1 < res.palette.size()) oss << ",";
        oss << " // [" << i << "]\n";
    }
    if (res.palette.empty()) {
        oss << "    0x000000\n";
    }
    oss << "};\n\n";

    // Indexed pixels (1 byte per pixel at native grid_w * grid_h)
    const size_t n_px = res.indexed.size();
    oss << "static const uint8_t " << sym << "_pixels[" << std::max<size_t>(1, n_px) << "] = {\n";
    if (n_px == 0) {
        oss << "    0\n";
    } else {
        const int cols = (res.grid_w > 0 && res.grid_w <= 24) ? res.grid_w : 16;
        for (size_t i = 0; i < n_px; ++i) {
            if (static_cast<int>(i) % cols == 0) oss << "    ";
            oss << static_cast<int>(res.indexed[i]);
            if (i + 1 < n_px) oss << ", ";
            if (static_cast<int>(i + 1) % cols == 0 || i + 1 == n_px) oss << "\n";
        }
    }
    oss << "};\n";
    return oss.str();
}

} // namespace bitsmap

#endif // BITSMAP_IMPLEMENTATION_INCLUDED
#endif // BITSMAP_IMPLEMENTATION
