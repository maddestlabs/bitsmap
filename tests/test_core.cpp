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

int main() {
    test_palettes_io();
    test_grid_snap_exact_integer();
    test_grid_snap_drifted_ai_mixels();
    test_dither_and_gradients();

    if (failures > 0) {
        std::cerr << "\n" << failures << " test(s) FAILED.\n";
        return 1;
    }
    std::cout << "\nAll Bitsmap core single-header tests PASSED!\n";
    return 0;
}
