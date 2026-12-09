#define BITSMAP_IMPLEMENTATION
#include "bitsmap.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <vector>

using namespace bitsmap;

static int failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "[FAIL] " << msg << " (line " << __LINE__ << ")\n";   \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

static void test_palettes_io() {
    auto pico = get_builtin_palette(BuiltinPalette::PICO8);
    CHECK(pico.size() == 16, "PICO8 should have 16 colors");

    std::string hex = export_palette_hex(pico);
    auto parsed_hex = parse_palette_auto(hex);
    CHECK(parsed_hex.size() == 16, "parse_palette_auto(hex) count");
    CHECK(parsed_hex == pico, "hex roundtrip exact match");

    std::string gpl = export_palette_gpl(pico, "TestPICO8");
    auto parsed_gpl = parse_palette_auto(gpl);
    CHECK(parsed_gpl == pico, "gpl roundtrip exact match");

    std::string jasc = "JASC-PAL\n0100\n3\n255 0 0\n0 255 0\n0 0 255\n";
    auto parsed_jasc = parse_palette_auto(jasc);
    CHECK(parsed_jasc.size() == 3, "jasc count");
    CHECK(parsed_jasc[1] == (ColorRGBA{0, 255, 0, 255}), "jasc green match");

    std::cout << "[PASS] palettes_io\n";
}

// Build a 16x16 retro sprite with crisp 4-color pattern + transparent corners
static ImageRGBA make_test_sprite_16x16() {
    static constexpr ColorRGBA C0{  15,  56,  15, 255 }; // dark outline
    static constexpr ColorRGBA C1{  48,  98,  48, 255 }; // mid shadow
    static constexpr ColorRGBA C2{ 139, 172,  15, 255 }; // bright fill
    static constexpr ColorRGBA C3{ 255,  80,  60, 255 }; // red accent eye
    static constexpr ColorRGBA TR{   0,   0,   0,   0 }; // transparent

    ImageRGBA img;
    img.width = 16;
    img.height = 16;
    img.pixels.resize(16 * 16 * 4, 0);

    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            ColorRGBA c = TR;
            bool in_box = (x >= 2 && x <= 13 && y >= 2 && y <= 13);
            bool corner = ((x == 2 || x == 13) && (y == 2 || y == 13));
            if (in_box && !corner) {
                bool border = (x == 2 || x == 13 || y == 2 || y == 13);
                if (border) {
                    c = C0;
                } else if ((x == 5 || x == 10) && y == 6) {
                    c = C3;
                } else if ((x + y) % 3 == 0) {
                    c = C1;
                } else {
                    c = C2;
                }
            }
            size_t i = (static_cast<size_t>(y) * 16 + static_cast<size_t>(x)) * 4;
            img.pixels[i + 0] = c.r;
            img.pixels[i + 1] = c.g;
            img.pixels[i + 2] = c.b;
            img.pixels[i + 3] = c.a;
        }
    }
    return img;
}

static void test_grid_snap_exact_integer() {
    ImageRGBA sprite = make_test_sprite_16x16();
    const int scale = 7; // 112x112
    ImageRGBA upscaled;
    upscaled.width = sprite.width * scale;
    upscaled.height = sprite.height * scale;
    upscaled.pixels.resize(static_cast<size_t>(upscaled.width) * upscaled.height * 4);

    for (int y = 0; y < upscaled.height; ++y) {
        for (int x = 0; x < upscaled.width; ++x) {
            size_t s = (static_cast<size_t>(y / scale) * sprite.width + static_cast<size_t>(x / scale)) * 4;
            size_t d = (static_cast<size_t>(y) * upscaled.width + static_cast<size_t>(x)) * 4;
            for (int k = 0; k < 4; ++k) upscaled.pixels[d + k] = sprite.pixels[s + k];
        }
    }

    ProcessOptions opts = make_process_options(ProcessPreset::AiGridSnap);
    opts.max_colors = 4;
    ProcessResult res = process_rgba(upscaled.pixels.data(), upscaled.width, upscaled.height, opts);

    CHECK(res.ok, "exact grid snap ok");
    CHECK(res.grid_w == 16 && res.grid_h == 16,
          "exact grid snap recovered 16x16 (got " << res.grid_w << "x" << res.grid_h << ")");

    if (res.grid_w == 16 && res.grid_h == 16) {
        int mismatches = 0;
        for (size_t i = 0; i < sprite.pixels.size(); i += 4) {
            if (sprite.pixels[i + 3] == 0 && res.output.pixels[i + 3] == 0) continue;
            if (sprite.pixels[i + 0] != res.output.pixels[i + 0] ||
                sprite.pixels[i + 1] != res.output.pixels[i + 1] ||
                sprite.pixels[i + 2] != res.output.pixels[i + 2] ||
                sprite.pixels[i + 3] != res.output.pixels[i + 3]) {
                ++mismatches;
            }
        }
        CHECK(mismatches == 0, "exact grid snap zero pixel mismatches (got " << mismatches << ")");
    }
    std::cout << "[PASS] grid_snap_exact_integer (cell=" << res.detected_cell_x << "x" << res.detected_cell_y << ")\n";
}

// Simulate messy AI "faux pixel art": uneven cell widths (5, 6, 7 px drift) + 1px AA fringe mixels!
static void test_grid_snap_drifted_ai_mixels() {
    ImageRGBA sprite = make_test_sprite_16x16();
    static constexpr int cell_w[16] = { 6, 5, 7, 6, 6, 5, 7, 6, 6, 7, 5, 6, 6, 7, 5, 6 };
    static constexpr int cell_h[16] = { 6, 7, 5, 6, 6, 6, 5, 7, 6, 5, 7, 6, 6, 5, 7, 6 };

    std::vector<int> cx(17, 0), cy(17, 0);
    for (int i = 0; i < 16; ++i) {
        cx[i + 1] = cx[i] + cell_w[i];
        cy[i + 1] = cy[i] + cell_h[i];
    }

    ImageRGBA ai;
    ai.width = cx.back();
    ai.height = cy.back();
    ai.pixels.resize(static_cast<size_t>(ai.width) * ai.height * 4, 0);

    // Fill drifted cells
    for (int gy = 0; gy < 16; ++gy) {
        for (int gx = 0; gx < 16; ++gx) {
            size_t s = (static_cast<size_t>(gy) * 16 + static_cast<size_t>(gx)) * 4;
            for (int y = cy[gy]; y < cy[gy + 1]; ++y) {
                for (int x = cx[gx]; x < cx[gx + 1]; ++x) {
                    size_t d = (static_cast<size_t>(y) * ai.width + static_cast<size_t>(x)) * 4;
                    for (int k = 0; k < 4; ++k) ai.pixels[d + k] = sprite.pixels[s + k];
                }
            }
        }
    }

    // Inject 1px anti-aliased fringe mixels along cell borders
    ImageRGBA noisy = ai;
    for (int y = 1; y + 1 < ai.height; ++y) {
        for (int x = 1; x + 1 < ai.width; ++x) {
            size_t idx = (static_cast<size_t>(y) * ai.width + static_cast<size_t>(x)) * 4;
            size_t left = idx - 4;
            if (ai.pixels[idx + 3] == 255 && ai.pixels[left + 3] == 255 &&
                (ai.pixels[idx] != ai.pixels[left] || ai.pixels[idx + 1] != ai.pixels[left + 1])) {
                // Blend 25% of neighbor into border pixel (classic AI mixel bleed)
                for (int c = 0; c < 3; ++c) {
                    noisy.pixels[idx + c] = static_cast<uint8_t>((ai.pixels[idx + c] * 3 + ai.pixels[left + c]) / 4);
                }
            }
        }
    }

    ProcessOptions opts = make_process_options(ProcessPreset::AiGridSnap);
    opts.max_colors = 4;
    ProcessResult res = process_rgba(noisy.pixels.data(), noisy.width, noisy.height, opts);

    CHECK(res.ok, "drifted AI grid snap ok");
    CHECK(res.grid_w == 16 && res.grid_h == 16,
          "drifted AI grid snap recovered 16x16 (got " << res.grid_w << "x" << res.grid_h << ")");

    if (res.grid_w == 16 && res.grid_h == 16) {
        int mismatches = 0;
        for (size_t i = 0; i < sprite.pixels.size(); i += 4) {
            if (sprite.pixels[i + 3] == 0 && res.output.pixels[i + 3] == 0) continue;
            int dr = std::abs(static_cast<int>(sprite.pixels[i + 0]) - static_cast<int>(res.output.pixels[i + 0]));
            int dg = std::abs(static_cast<int>(sprite.pixels[i + 1]) - static_cast<int>(res.output.pixels[i + 1]));
            int db = std::abs(static_cast<int>(sprite.pixels[i + 2]) - static_cast<int>(res.output.pixels[i + 2]));
            if (dr > 2 || dg > 2 || db > 2 || sprite.pixels[i + 3] != res.output.pixels[i + 3]) {
                ++mismatches;
            }
        }
        CHECK(mismatches == 0, "drifted AI grid snap cleanly eliminated mixels (mismatches=" << mismatches << ")");
    }
    std::cout << "[PASS] grid_snap_drifted_ai_mixels (cell=" << res.detected_cell_x << "x" << res.detected_cell_y << ")\n";
}

static void test_dither_and_gradients() {
    const DitherMode modes[] = {
        DitherMode::None,
        DitherMode::Bayer2x2,
        DitherMode::Bayer4x4,
        DitherMode::Bayer8x8,
        DitherMode::Cluster4x4,
        DitherMode::Cluster8x8,
        DitherMode::BlueNoise,
        DitherMode::FloydSteinberg,
        DitherMode::Atkinson,
        DitherMode::SierraLite,
        DitherMode::Stucki
    };

    for (DitherMode m : modes) {
        ProcessOptions opts = make_process_options(ProcessPreset::DitherGradient);
        opts.dither = m;
        opts.gradient.width = 64;
        opts.gradient.height = 48;
        opts.export_scale = 2;
        ProcessResult res = generate_gradient(opts);
        CHECK(res.ok, "gradient ok for dither mode");
        CHECK(res.grid_w == 64 && res.grid_h == 48, "gradient grid dims");
        CHECK(res.output.width == 128 && res.output.height == 96, "export_scale 2x dims");
        CHECK(res.indexed.size() == 64 * 48, "indexed buffer size");
    }

    // Radial gradient + outline test on sprite
    ImageRGBA sprite = make_test_sprite_16x16();
    ProcessOptions opts = make_process_options(ProcessPreset::GameBoy);
    opts.pixel_size = 1;
    opts.add_outline = true;
    opts.outline_color = { 0, 0, 0, 255 };
    ProcessResult res = process_rgba(sprite.pixels.data(), sprite.width, sprite.height, opts);
    CHECK(res.ok, "outline pass ok");
    // Pixel (1, 3) was transparent and adjacent to opaque (2, 3), so it should now be outlined
    size_t p_idx = (3 * 16 + 1) * 4;
    CHECK(res.output.pixels[p_idx + 3] == 255 && res.output.pixels[p_idx + 0] == 0,
          "1px outline applied to adjacent transparent pixel");

    std::cout << "[PASS] dither_and_gradients\n";
}

static void test_dark_pixels_and_outlines() {
    // 1. Opaque scene: bright cyan square on mid-tone slate background
    ImageRGBA scene;
    scene.width = 32;
    scene.height = 32;
    scene.pixels.resize(32 * 32 * 4, 255);
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            size_t idx = (static_cast<size_t>(y) * 32 + static_cast<size_t>(x)) * 4;
            bool inside = (x >= 10 && x < 22 && y >= 10 && y < 22);
            scene.pixels[idx + 0] = inside ? 96  : 90;
            scene.pixels[idx + 1] = inside ? 232 : 100;
            scene.pixels[idx + 2] = inside ? 212 : 130;
            scene.pixels[idx + 3] = 255;
        }
    }

    // Alpha outline should not modify an opaque scene
    ProcessOptions alpha_opts = make_process_options(ProcessPreset::RetroPixel);
    alpha_opts.pixel_size = 1;
    alpha_opts.dither = DitherMode::None;
    alpha_opts.palette_mode = PaletteMode::Builtin;
    alpha_opts.builtin_palette = BuiltinPalette::PICO8;
    alpha_opts.add_outline = true;
    alpha_opts.outline_mode = OutlineMode::Alpha;
    alpha_opts.outline_color = { 10, 11, 12, 255 };
    ProcessResult alpha_res = process_rgba(scene.pixels.data(), scene.width, scene.height, alpha_opts);
    CHECK(alpha_res.ok, "alpha outline on opaque scene ok");
    int alpha_outline_hits = 0;
    for (size_t i = 0; i < alpha_res.output.pixels.size(); i += 4) {
        if (alpha_res.output.pixels[i] == 10 && alpha_res.output.pixels[i + 1] == 11 && alpha_res.output.pixels[i + 2] == 12) {
            ++alpha_outline_hits;
        }
    }
    CHECK(alpha_outline_hits == 0, "alpha outline leaves opaque scene untouched");

    // Edge outline should paint 1px outline along the square's darker exterior border
    ProcessOptions edge_opts = alpha_opts;
    edge_opts.outline_mode = OutlineMode::Edge;
    edge_opts.outline_threshold = 0.18f;
    ProcessResult edge_res = process_rgba(scene.pixels.data(), scene.width, scene.height, edge_opts);
    CHECK(edge_res.ok, "edge outline on opaque scene ok");
    size_t border_px = (10 * 32 + 9) * 4; // darker background pixel immediately left of bright square
    size_t inner_px  = (15 * 32 + 15) * 4;
    CHECK(edge_res.output.pixels[border_px + 0] == 10 &&
          edge_res.output.pixels[border_px + 1] == 11 &&
          edge_res.output.pixels[border_px + 2] == 12,
          "edge outline applied to darker side of opaque boundary");
    CHECK(!(edge_res.output.pixels[inner_px + 0] == 10 && edge_res.output.pixels[inner_px + 1] == 11),
          "edge outline preserves bright interior");

    // Sel-Out should darken boundary pixels while staying strictly within the palette
    ProcessOptions sel_opts = edge_opts;
    sel_opts.outline_mode = OutlineMode::SelOut;
    ProcessResult sel_res = process_rgba(scene.pixels.data(), scene.width, scene.height, sel_opts);
    CHECK(sel_res.ok, "sel-out outline ok");
    CHECK(sel_res.palette.size() == 16, "sel-out stays strictly within PICO-8 palette");
    int orig_border_luma = alpha_res.output.pixels[border_px + 0] + alpha_res.output.pixels[border_px + 1] + alpha_res.output.pixels[border_px + 2];
    int sel_border_luma  = sel_res.output.pixels[border_px + 0] + sel_res.output.pixels[border_px + 1] + sel_res.output.pixels[border_px + 2];
    CHECK(sel_border_luma < orig_border_luma, "sel-out darkens boundary pixel using darker palette shade");

    // 2. Dark-preserving downsampling: thin 1px dark line across bright cyan field
    ImageRGBA line_img;
    line_img.width = 64;
    line_img.height = 64;
    line_img.pixels.resize(64 * 64 * 4, 255);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            size_t idx = (static_cast<size_t>(y) * 64 + static_cast<size_t>(x)) * 4;
            bool on_line = (y == 32);
            line_img.pixels[idx + 0] = on_line ? 20  : 100;
            line_img.pixels[idx + 1] = on_line ? 22  : 230;
            line_img.pixels[idx + 2] = on_line ? 34  : 210;
            line_img.pixels[idx + 3] = 255;
        }
    }

    for (SamplingMode sm : { SamplingMode::BoxArea, SamplingMode::ClusterMode }) {
        ProcessOptions base_dp = make_process_options(ProcessPreset::RetroPixel);
        base_dp.sampling = sm;
        base_dp.pixel_size = 4;
        base_dp.dither = DitherMode::None;
        base_dp.max_colors = 8;
        base_dp.dark_preserve = 0.0f;
        ProcessResult r0 = process_rgba(line_img.pixels.data(), line_img.width, line_img.height, base_dp);

        ProcessOptions strong_dp = base_dp;
        strong_dp.dark_preserve = 1.0f;
        ProcessResult r1 = process_rgba(line_img.pixels.data(), line_img.width, line_img.height, strong_dp);

        CHECK(r0.ok && r1.ok, "dark_preserve runs ok");
        size_t row_idx = (8 * 16 + 8) * 4; // row 32 / 4 = 8
        int luma0 = r0.output.pixels[row_idx + 0] + r0.output.pixels[row_idx + 1] + r0.output.pixels[row_idx + 2];
        int luma1 = r1.output.pixels[row_idx + 0] + r1.output.pixels[row_idx + 1] + r1.output.pixels[row_idx + 2];
        CHECK(luma1 < luma0 - 150, "dark_preserve keeps thin dark line from washing out (luma0=" << luma0 << ", luma1=" << luma1 << ")");
    }

    // 3. Dark-only edge accent: deepens dark side of step edge without brightening bright side
    ImageRGBA step_img;
    step_img.width = 32;
    step_img.height = 16;
    step_img.pixels.resize(32 * 16 * 4, 255);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 32; ++x) {
            size_t idx = (static_cast<size_t>(y) * 32 + static_cast<size_t>(x)) * 4;
            uint8_t v = (x < 16) ? 100 : 210;
            step_img.pixels[idx + 0] = v;
            step_img.pixels[idx + 1] = v;
            step_img.pixels[idx + 2] = v;
            step_img.pixels[idx + 3] = 255;
        }
    }
    ProcessOptions ed_opts = make_process_options(ProcessPreset::RetroPixel);
    ed_opts.pixel_size = 1;
    ed_opts.dither = DitherMode::None;
    ed_opts.max_colors = 32;
    ed_opts.adjust.edge_darken = 1.5f;
    ProcessResult ed_res = process_rgba(step_img.pixels.data(), step_img.width, step_img.height, ed_opts);
    CHECK(ed_res.ok, "edge_darken pass ok");
    size_t dark_side = (8 * 32 + 15) * 4;
    size_t bright_side = (8 * 32 + 16) * 4;
    CHECK(ed_res.output.pixels[dark_side + 0] < 95, "edge_darken deepens dark side of step edge");
    CHECK(ed_res.output.pixels[bright_side + 0] <= 212, "edge_darken does not create bright halo on bright side");

    std::cout << "[PASS] dark_pixels_and_outlines\n";
}

int main() {
    test_palettes_io();
    test_grid_snap_exact_integer();
    test_grid_snap_drifted_ai_mixels();
    test_dither_and_gradients();
    test_dark_pixels_and_outlines();

    if (failures > 0) {
        std::cerr << "\n" << failures << " test(s) FAILED.\n";
        return 1;
    }
    std::cout << "\nAll Bitsmap core single-header tests PASSED!\n";
    return 0;
}
