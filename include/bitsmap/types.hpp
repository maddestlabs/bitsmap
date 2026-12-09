#pragma once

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
