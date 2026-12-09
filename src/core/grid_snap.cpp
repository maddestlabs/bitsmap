#include "internal.hpp"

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
