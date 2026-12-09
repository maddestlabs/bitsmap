#include "internal.hpp"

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
