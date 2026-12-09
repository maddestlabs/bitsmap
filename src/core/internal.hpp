#pragma once

#include "bitsmap/palettes.hpp"
#include "bitsmap/processor.hpp"
#include "bitsmap/types.hpp"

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
