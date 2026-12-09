#include "internal.hpp"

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
