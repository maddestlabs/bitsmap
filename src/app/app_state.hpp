#pragma once

#include "bitsmap.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace bitsmap_app {

enum class ViewMode : uint8_t {
    SplitWipe = 0,
    PixelOnly,
    OriginalOnly
};

enum class MobileTab : uint8_t {
    Grid = 0,
    Palette,
    Dither,
    Fx
};

struct AppState {
    // Source raster
    std::vector<uint8_t> rgba;
    int image_w = 0;
    int image_h = 0;
    std::string image_name = "demo_scene.png";
    bool src_texture_dirty = true;

    // Processing options & output
    bitsmap::ProcessPreset active_preset = bitsmap::ProcessPreset::RetroPixel;
    bitsmap::ProcessOptions opts = bitsmap::make_process_options(bitsmap::ProcessPreset::RetroPixel);
    bitsmap::ProcessResult result{};
    bool process_dirty = true;
    bool out_texture_dirty = true;
    double last_process_ms = 0.0;

    // Viewport state
    ViewMode view_mode = ViewMode::SplitWipe;
    float zoom = 1.0f;
    float pan_x = 0.0f;
    float pan_y = 0.0f;
    float split_pos = 0.5f;
    bool show_grid = false;

    // Responsive mobile sheet state
    MobileTab mobile_tab = MobileTab::Grid;
    bool mobile_sheet_collapsed = false;

    // UI feedback toast
    std::string toast_text;
    double toast_timer = 0.0;

    void show_toast(const std::string& msg, double duration_sec = 2.4) {
        toast_text = msg;
        toast_timer = duration_sec;
    }

    void reset_view() {
        zoom = 1.0f;
        pan_x = 0.0f;
        pan_y = 0.0f;
    }

    void apply_preset(bitsmap::ProcessPreset preset) {
        active_preset = preset;
        const auto saved_custom = opts.custom_palette;
        const int saved_export_scale = opts.export_scale;
        opts = bitsmap::make_process_options(preset);
        if (!saved_custom.empty()) {
            opts.custom_palette = saved_custom;
        }
        opts.export_scale = saved_export_scale;
        process_dirty = true;
    }

    void mark_dirty() {
        process_dirty = true;
    }

    void reprocess_if_needed() {
        if (!process_dirty) return;
        process_dirty = false;

        // Always process at 1x native pixel grid for live preview; export_scale is applied on save.
        bitsmap::ProcessOptions preview_opts = opts;
        preview_opts.export_scale = 1;

        auto t0 = std::chrono::steady_clock::now();
        if (preview_opts.source_mode == bitsmap::SourceMode::Image) {
            if (rgba.empty() || image_w <= 0 || image_h <= 0) return;
            result = bitsmap::process_rgba(rgba.data(), image_w, image_h, preview_opts);
        } else {
            result = bitsmap::generate_gradient(preview_opts);
        }
        auto t1 = std::chrono::steady_clock::now();
        last_process_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        out_texture_dirty = true;
    }

    // Generate a vibrant 256x256 retro sunset + geometric shrine demo image
    void generate_demo_image() {
        constexpr int W = 256;
        constexpr int H = 256;
        image_w = W;
        image_h = H;
        image_name = "demo_sunset.png";
        rgba.assign(static_cast<size_t>(W) * static_cast<size_t>(H) * 4, 255);

        auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
        auto clamp01 = [](float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); };

        for (int y = 0; y < H; ++y) {
            float fy = static_cast<float>(y) / static_cast<float>(H - 1);
            for (int x = 0; x < W; ++x) {
                float fx = static_cast<float>(x) / static_cast<float>(W - 1);

                // Twilight sky gradient
                float r = lerp(24.0f, 238.0f, std::pow(fy, 1.35f));
                float g = lerp(22.0f, 118.0f, std::pow(fy, 1.6f));
                float b = lerp(64.0f, 108.0f, std::sin(fy * 3.14159f) * 0.85f + 0.15f);

                // Glowing retro sun
                float sdx = fx - 0.50f;
                float sdy = fy - 0.44f;
                float sd = std::sqrt(sdx * sdx + sdy * sdy);
                if (sd < 0.24f) {
                    float glow = clamp01((0.24f - sd) / 0.24f);
                    r = lerp(r, 255.0f, glow * 0.45f);
                    g = lerp(g, 196.0f, glow * 0.35f);
                    b = lerp(b, 88.0f, glow * 0.25f);
                }
                if (sd < 0.145f) {
                    float st = clamp01((fy - 0.30f) / 0.28f);
                    r = 255.0f;
                    g = lerp(242.0f, 92.0f, st);
                    b = lerp(110.0f, 96.0f, st);
                    // Synthwave horizontal sun stripes on lower half
                    if (fy > 0.45f && ((y / 5) % 2 == 0)) {
                        r = lerp(r, 128.0f, 0.55f);
                        g = lerp(g, 38.0f, 0.55f);
                        b = lerp(b, 86.0f, 0.55f);
                    }
                }

                // Distant mountain range
                float m1 = 0.58f + 0.09f * std::sin(fx * 9.5f + 0.4f) + 0.045f * std::cos(fx * 21.0f);
                if (fy > m1) {
                    float shade = clamp01((fy - m1) * 4.5f);
                    r = lerp(74.0f, 42.0f, shade);
                    g = lerp(42.0f, 34.0f, shade);
                    b = lerp(88.0f, 68.0f, shade);
                }

                // Foreground ridge
                float m2 = 0.69f + 0.06f * std::cos(fx * 13.0f - 1.1f) + 0.025f * std::sin(fx * 29.0f);
                if (fy > m2) {
                    float t = clamp01((fy - m2) * 5.0f);
                    r = lerp(34.0f, 18.0f, t);
                    g = lerp(52.0f, 24.0f, t);
                    b = lerp(72.0f, 38.0f, t);
                }

                // Water reflection below y = 0.78
                if (fy > 0.78f) {
                    float wt = clamp01((fy - 0.78f) / 0.22f);
                    float shimmer = std::sin(fx * 60.0f + fy * 140.0f) * 0.5f + 0.5f;
                    float sun_col = std::exp(-std::pow((fx - 0.50f) * 6.5f, 2.0f));
                    r = lerp(26.0f, 248.0f, sun_col * (0.45f + 0.45f * shimmer));
                    g = lerp(34.0f, 156.0f, sun_col * (0.35f + 0.40f * shimmer));
                    b = lerp(62.0f, 112.0f, (1.0f - wt) * 0.4f + sun_col * 0.25f);
                }

                // Crisp foreground pixel-art-friendly diamond emblem
                float ex = std::fabs(fx - 0.50f);
                float ey = std::fabs(fy - 0.72f);
                if (ex + ey < 0.065f) {
                    r = 96.0f; g = 232.0f; b = 212.0f;
                    if (ex + ey > 0.052f) {
                        r = 22.0f; g = 24.0f; b = 36.0f;
                    }
                }

                size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(W) + static_cast<size_t>(x)) * 4;
                rgba[idx + 0] = static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f));
                rgba[idx + 1] = static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f));
                rgba[idx + 2] = static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f));
                rgba[idx + 3] = 255;
            }
        }

        src_texture_dirty = true;
        process_dirty = true;
        reset_view();
    }
};

} // namespace bitsmap_app
