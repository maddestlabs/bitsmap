#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "bitsmap.hpp"
#include "../app/png_writer.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string to_lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool is_supported_image_ext(const fs::path& p) {
    std::string ext = to_lower(p.extension().string());
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" ||
           ext == ".bmp" || ext == ".tga" || ext == ".gif";
}

bool parse_wh(const std::string& s, int& w, int& h) {
    auto pos = s.find_first_of("xX,");
    if (pos == std::string::npos) return false;
    try {
        w = std::stoi(s.substr(0, pos));
        h = std::stoi(s.substr(pos + 1));
        return (w >= 0 && h >= 0 && (w > 0 || h > 0));
    } catch (...) {
        return false;
    }
}

bool parse_xy_float(const std::string& s, float& x, float& y) {
    auto pos = s.find_first_of(",xX");
    if (pos == std::string::npos) return false;
    try {
        x = std::stof(s.substr(0, pos));
        y = std::stof(s.substr(pos + 1));
        return true;
    } catch (...) {
        return false;
    }
}

bool parse_preset(const std::string& raw, bitsmap::ProcessPreset& out) {
    std::string s = to_lower(raw);
    if (s == "retro" || s == "retropixel")        { out = bitsmap::ProcessPreset::RetroPixel; return true; }
    if (s == "snap" || s == "aigridsnap" || s == "ai-grid-snap" || s == "gridsnap") {
        out = bitsmap::ProcessPreset::AiGridSnap; return true;
    }
    if (s == "gameboy" || s == "gb" || s == "dmg") { out = bitsmap::ProcessPreset::GameBoy; return true; }
    if (s == "1bit" || s == "1bitmac" || s == "mac") { out = bitsmap::ProcessPreset::OneBitMac; return true; }
    if (s == "gradient" || s == "dithergradient") { out = bitsmap::ProcessPreset::DitherGradient; return true; }
    return false;
}

bool parse_sampling(const std::string& raw, bitsmap::SamplingMode& out) {
    std::string s = to_lower(raw);
    if (s == "nearest" || s == "near")        { out = bitsmap::SamplingMode::Nearest; return true; }
    if (s == "box" || s == "boxarea" || s == "area") { out = bitsmap::SamplingMode::BoxArea; return true; }
    if (s == "cluster" || s == "clustermode") { out = bitsmap::SamplingMode::ClusterMode; return true; }
    if (s == "snap" || s == "auto" || s == "autogridsnap") { out = bitsmap::SamplingMode::AutoGridSnap; return true; }
    return false;
}

bool parse_dither(const std::string& raw, bitsmap::DitherMode& out) {
    std::string s = to_lower(raw);
    if (s == "none" || s == "off")            { out = bitsmap::DitherMode::None; return true; }
    if (s == "bayer2" || s == "bayer2x2")     { out = bitsmap::DitherMode::Bayer2x2; return true; }
    if (s == "bayer4" || s == "bayer4x4")     { out = bitsmap::DitherMode::Bayer4x4; return true; }
    if (s == "bayer8" || s == "bayer8x8")     { out = bitsmap::DitherMode::Bayer8x8; return true; }
    if (s == "cluster4" || s == "cluster4x4") { out = bitsmap::DitherMode::Cluster4x4; return true; }
    if (s == "cluster8" || s == "cluster8x8") { out = bitsmap::DitherMode::Cluster8x8; return true; }
    if (s == "bluenoise" || s == "blue")      { out = bitsmap::DitherMode::BlueNoise; return true; }
    if (s == "floyd" || s == "floydsteinberg" || s == "fs") { out = bitsmap::DitherMode::FloydSteinberg; return true; }
    if (s == "atkinson" || s == "mac")        { out = bitsmap::DitherMode::Atkinson; return true; }
    if (s == "sierra" || s == "sierralite")   { out = bitsmap::DitherMode::SierraLite; return true; }
    if (s == "stucki")                        { out = bitsmap::DitherMode::Stucki; return true; }
    return false;
}

bool parse_metric(const std::string& raw, bitsmap::ColorMetric& out) {
    std::string s = to_lower(raw);
    if (s == "oklab")   { out = bitsmap::ColorMetric::Oklab; return true; }
    if (s == "redmean") { out = bitsmap::ColorMetric::Redmean; return true; }
    if (s == "rgb")     { out = bitsmap::ColorMetric::RGB; return true; }
    return false;
}

bool parse_builtin_palette(const std::string& raw, bitsmap::BuiltinPalette& out) {
    std::string s = to_lower(raw);
    if (s == "gameboy" || s == "gb" || s == "dmg") { out = bitsmap::BuiltinPalette::GameBoy; return true; }
    if (s == "gbpocket" || s == "pocket")     { out = bitsmap::BuiltinPalette::GameBoyPocket; return true; }
    if (s == "1bit" || s == "onebit" || s == "bw") { out = bitsmap::BuiltinPalette::OneBit; return true; }
    if (s == "cga" || s == "cga4")            { out = bitsmap::BuiltinPalette::CGA4; return true; }
    if (s == "nes")                           { out = bitsmap::BuiltinPalette::NES; return true; }
    if (s == "c64")                           { out = bitsmap::BuiltinPalette::C64; return true; }
    if (s == "pico8" || s == "pico-8")        { out = bitsmap::BuiltinPalette::PICO8; return true; }
    if (s == "db16")                          { out = bitsmap::BuiltinPalette::DB16; return true; }
    if (s == "sweetie16")                     { out = bitsmap::BuiltinPalette::Sweetie16; return true; }
    if (s == "endesga32")                     { out = bitsmap::BuiltinPalette::Endesga32; return true; }
    if (s == "doom")                          { out = bitsmap::BuiltinPalette::Doom; return true; }
    if (s == "vga16" || s == "ega16")         { out = bitsmap::BuiltinPalette::VGA16; return true; }
    return false;
}

bool read_text_file(const fs::path& p, std::string& out) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

bool write_binary_file(const fs::path& p, const uint8_t* data, size_t size) {
    if (p.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(p.parent_path(), ec);
    }
    std::ofstream ofs(p, std::ios::binary);
    if (!ofs) return false;
    ofs.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    return ofs.good();
}

void print_help() {
    std::cout <<
R"(Bitsmap CLI v0.1.0 — Retro Pixel-Art Converter, Dither Engine & AI Grid Snapper

Usage:
  bitsmap-cli <input_file_or_dir> [options]
  bitsmap-cli --gradient <linear|radial> -o <out.png> [options]

General:
  -i, --input <path>        Input image file or directory (for batch processing)
  -o, --output <path>       Output PNG file (or output directory in batch mode)
  --preset <name>           Base preset: retro | snap | gameboy | 1bit | gradient
  --indexed                 Write true 8-bit indexed-color PNG (PLTE + tRNS)
  --export-palette <path>   Save resolved palette (.hex or .gpl)
  --export-header <path.h>  Save native-grid C/C++ header byte array
  --symbol <name>           C identifier prefix for --export-header
  -q, --quiet               Suppress progress output
  -h, --help                Show this help
  --version                 Show version

Sampling & Grid Alignment:
  --sampling <mode>         nearest | box | cluster | snap
  --pixel-size <N>          Block size divisor (default: 4)
  --target <WxH>            Target pixel grid (e.g. 64x64, 64x0, 0x64)
  --offset <X,Y>            Sub-pixel sampling offset (-0.5..0.5)
  --min-cell <N>            AutoGridSnap min cell size (default: 2)
  --max-cell <N>            AutoGridSnap max cell size (default: 32)
  --snap-tol <F>            AutoGridSnap drift tolerance (default: 0.35)
  --no-trim-mixels          Disable 1px border mixel trimming in AutoGridSnap

Palette & Dithering:
  --palette <spec>          oklab | median | <builtin> | <file.hex/.gpl/.pal>
                            Built-ins: gameboy, gbpocket, 1bit, cga, nes, c64,
                                       pico8, db16, sweetie16, endesga32, doom, vga16
  --colors <N>              Max colors for oklab/median quantization (2..256)
  --dither <mode>           none | bayer2 | bayer4 | bayer8 | cluster4 | cluster8
                            bluenoise | floyd | atkinson | sierra | stucki
  --dither-strength <F>     Dither strength (0.0..1.5)
  --metric <mode>           Color distance: oklab | redmean | rgb

Procedural Gradient:
  --gradient <mode>         linear | radial
  --size <WxH>              Gradient canvas size (default: 160x120)
  --angle <deg>             Linear gradient angle in degrees (default: 90)

Pre-Adjust & Post-FX:
  --brightness <F>          -1.0..1.0
  --contrast <F>            0.0..3.0
  --saturation <F>          0.0..3.0
  --gamma <F>               0.2..3.0
  --hue <deg>               -180..180
  --sharpen <F>             0.0..2.0
  --edge-darken <F>         0.0..2.0 (dark-only edge/valley emphasis, no bright halos)
  --dark-preserve <F>       0.0..1.0 (dark/line-aware downsampling bias)
  --blur <F>                0.0..4.0
  --alpha-threshold <0..255>
  --outline [RRGGBB]        Add 1px outline (optional hex color)
  --outline-mode <mode>     alpha | edge | selout (default: edge)
  --outline-threshold <F>   0.04..0.80 Oklab edge threshold for edge/selout (default: 0.22)
  --scale <N>               Integer nearest-neighbor export upscale (1..32)

Examples:
  bitsmap-cli sprite.png --preset snap -o sprite_clean.png
  bitsmap-cli photo.jpg --preset gameboy --scale 4 -o photo_gb.png
  bitsmap-cli ./sprites/ -o ./out/ --preset snap --palette pico8 --dither none
  bitsmap-cli --gradient linear --size 160x120 --palette pico8 --dither bayer8 -o sky.png
)";
}

bool process_single_file(const fs::path& in_path,
                         const fs::path& out_path,
                         const bitsmap::ProcessOptions& opts,
                         const fs::path& export_pal_path,
                         const fs::path& export_hdr_path,
                         const std::string& symbol_name,
                         bool indexed_png,
                         bool quiet) {
    int w = 0, h = 0, comp = 0;
    unsigned char* pixels = stbi_load(in_path.string().c_str(), &w, &h, &comp, 4);
    if (!pixels) {
        std::cerr << "[ERROR] Failed to decode image: " << in_path.string() << "\n";
        return false;
    }

    auto t0 = std::chrono::steady_clock::now();
    bitsmap::ProcessOptions run_opts = opts;
    if (indexed_png) run_opts.export_scale = 1; // indexed PNG upscales indexed buffer directly
    bitsmap::ProcessResult res = bitsmap::process_rgba(pixels, w, h, run_opts);
    auto t1 = std::chrono::steady_clock::now();
    stbi_image_free(pixels);

    if (!res.ok || res.output.empty()) {
        std::cerr << "[ERROR] Processing failed for " << in_path.string() << ": " << res.error << "\n";
        return false;
    }

    std::vector<uint8_t> png = indexed_png
        ? bitsmap_app::encode_png_indexed(res.indexed.data(), res.output.pixels.data(),
                                          res.grid_w, res.grid_h, res.palette, opts.export_scale)
        : bitsmap_app::encode_png_rgba(res.output.pixels.data(), res.output.width, res.output.height);
    if (!write_binary_file(out_path, png.data(), png.size())) {
        std::cerr << "[ERROR] Failed to write PNG: " << out_path.string() << "\n";
        return false;
    }

    if (!export_pal_path.empty()) {
        std::string ext = to_lower(export_pal_path.extension().string());
        std::string pal_txt = (ext == ".gpl")
            ? bitsmap::export_palette_gpl(res.palette, export_pal_path.stem().string())
            : bitsmap::export_palette_hex(res.palette);
        if (!write_binary_file(export_pal_path, reinterpret_cast<const uint8_t*>(pal_txt.data()), pal_txt.size())) {
            std::cerr << "[ERROR] Failed to write palette: " << export_pal_path.string() << "\n";
            return false;
        }
    }

    if (!export_hdr_path.empty()) {
        std::string sym = symbol_name.empty() ? in_path.stem().string() : symbol_name;
        std::string hdr = bitsmap::export_c_header(res, sym);
        if (!write_binary_file(export_hdr_path, reinterpret_cast<const uint8_t*>(hdr.data()), hdr.size())) {
            std::cerr << "[ERROR] Failed to write C header: " << export_hdr_path.string() << "\n";
            return false;
        }
    }

    if (!quiet) {
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        int out_w = indexed_png ? (res.grid_w * std::clamp(opts.export_scale, 1, 32)) : res.output.width;
        int out_h = indexed_png ? (res.grid_h * std::clamp(opts.export_scale, 1, 32)) : res.output.height;
        std::printf("[OK] %s (%dx%d) -> %s (%s, grid %dx%d, cell %.1fx%.1f, out %dx%d, %zu colors, %.1f ms)\n",
                    in_path.filename().string().c_str(), w, h,
                    out_path.string().c_str(),
                    indexed_png ? "PLTE" : "RGBA",
                    res.grid_w, res.grid_h,
                    res.detected_cell_x, res.detected_cell_y,
                    out_w, out_h,
                    res.palette.size(), ms);
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc <= 1) {
        print_help();
        return 0;
    }

    // Pass 1: check --help / --version and apply --preset first so later flags override cleanly
    bitsmap::ProcessOptions opts = bitsmap::make_process_options(bitsmap::ProcessPreset::RetroPixel);
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_help();
            return 0;
        }
        if (arg == "--version") {
            std::cout << "bitsmap-cli 0.1.0\n";
            return 0;
        }
        if (arg == "--preset" && i + 1 < argc) {
            bitsmap::ProcessPreset pre{};
            if (!parse_preset(argv[++i], pre)) {
                std::cerr << "[ERROR] Unknown preset: " << argv[i] << "\n";
                return 1;
            }
            opts = bitsmap::make_process_options(pre);
        }
    }

    // Pass 2: parse all options
    fs::path input_path;
    fs::path output_path;
    fs::path export_pal_path;
    fs::path export_hdr_path;
    std::string symbol_name;
    bool indexed_png = false;
    bool quiet = false;

    auto require_arg = [&](int& i, const char* name) -> std::string {
        if (i + 1 >= argc) {
            std::cerr << "[ERROR] Missing value for " << name << "\n";
            std::exit(1);
        }
        return argv[++i];
    };

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--preset") {
            ++i; // already applied in pass 1
        } else if (arg == "-i" || arg == "--input") {
            input_path = require_arg(i, arg.c_str());
        } else if (arg == "-o" || arg == "--output") {
            output_path = require_arg(i, arg.c_str());
        } else if (arg == "--export-palette") {
            export_pal_path = require_arg(i, "--export-palette");
        } else if (arg == "--export-header") {
            export_hdr_path = require_arg(i, "--export-header");
        } else if (arg == "--symbol") {
            symbol_name = require_arg(i, "--symbol");
        } else if (arg == "--indexed") {
            indexed_png = true;
        } else if (arg == "-q" || arg == "--quiet") {
            quiet = true;
        } else if (arg == "--sampling") {
            std::string v = require_arg(i, "--sampling");
            if (!parse_sampling(v, opts.sampling)) {
                std::cerr << "[ERROR] Unknown sampling mode: " << v << "\n";
                return 1;
            }
        } else if (arg == "--pixel-size") {
            opts.pixel_size = std::max(1, std::stoi(require_arg(i, "--pixel-size")));
        } else if (arg == "--target") {
            std::string v = require_arg(i, "--target");
            if (!parse_wh(v, opts.target_w, opts.target_h)) {
                std::cerr << "[ERROR] Invalid --target WxH: " << v << "\n";
                return 1;
            }
        } else if (arg == "--offset") {
            std::string v = require_arg(i, "--offset");
            if (!parse_xy_float(v, opts.x_offset, opts.y_offset)) {
                std::cerr << "[ERROR] Invalid --offset X,Y: " << v << "\n";
                return 1;
            }
        } else if (arg == "--min-cell") {
            opts.grid_snap.min_cell_size = std::max(2, std::stoi(require_arg(i, "--min-cell")));
        } else if (arg == "--max-cell") {
            opts.grid_snap.max_cell_size = std::max(2, std::stoi(require_arg(i, "--max-cell")));
        } else if (arg == "--snap-tol") {
            opts.grid_snap.snap_tolerance = std::stof(require_arg(i, "--snap-tol"));
        } else if (arg == "--no-trim-mixels") {
            opts.grid_snap.trim_border_mixels = false;
        } else if (arg == "--palette") {
            std::string v = require_arg(i, "--palette");
            std::string lv = to_lower(v);
            bitsmap::BuiltinPalette bp{};
            if (lv == "oklab" || lv == "auto") {
                opts.palette_mode = bitsmap::PaletteMode::AutoOklab;
            } else if (lv == "median" || lv == "mediancut") {
                opts.palette_mode = bitsmap::PaletteMode::AutoMedianCut;
            } else if (parse_builtin_palette(v, bp)) {
                opts.palette_mode = bitsmap::PaletteMode::Builtin;
                opts.builtin_palette = bp;
            } else {
                std::string text;
                if (!read_text_file(fs::path(v), text)) {
                    std::cerr << "[ERROR] Unknown palette or unreadable file: " << v << "\n";
                    return 1;
                }
                auto pal = bitsmap::parse_palette_auto(text);
                if (pal.empty()) {
                    std::cerr << "[ERROR] No valid colors found in palette file: " << v << "\n";
                    return 1;
                }
                opts.custom_palette = std::move(pal);
                opts.palette_mode = bitsmap::PaletteMode::Custom;
            }
        } else if (arg == "--colors") {
            opts.max_colors = std::clamp(std::stoi(require_arg(i, "--colors")), 2, 256);
        } else if (arg == "--dither") {
            std::string v = require_arg(i, "--dither");
            if (!parse_dither(v, opts.dither)) {
                std::cerr << "[ERROR] Unknown dither mode: " << v << "\n";
                return 1;
            }
        } else if (arg == "--dither-strength") {
            opts.dither_strength = std::stof(require_arg(i, "--dither-strength"));
        } else if (arg == "--metric") {
            std::string v = require_arg(i, "--metric");
            if (!parse_metric(v, opts.metric)) {
                std::cerr << "[ERROR] Unknown color metric: " << v << "\n";
                return 1;
            }
        } else if (arg == "--gradient") {
            std::string v = to_lower(require_arg(i, "--gradient"));
            if (v == "linear") opts.source_mode = bitsmap::SourceMode::LinearGradient;
            else if (v == "radial") opts.source_mode = bitsmap::SourceMode::RadialGradient;
            else {
                std::cerr << "[ERROR] Unknown gradient mode: " << v << " (use linear or radial)\n";
                return 1;
            }
        } else if (arg == "--size") {
            std::string v = require_arg(i, "--size");
            int gw = 160, gh = 120;
            if (!parse_wh(v, gw, gh) || gw <= 0 || gh <= 0) {
                std::cerr << "[ERROR] Invalid --size WxH: " << v << "\n";
                return 1;
            }
            opts.gradient.width = gw;
            opts.gradient.height = gh;
        } else if (arg == "--angle") {
            opts.gradient.angle_deg = std::stof(require_arg(i, "--angle"));
        } else if (arg == "--brightness") {
            opts.adjust.brightness = std::stof(require_arg(i, "--brightness"));
        } else if (arg == "--contrast") {
            opts.adjust.contrast = std::stof(require_arg(i, "--contrast"));
        } else if (arg == "--saturation") {
            opts.adjust.saturation = std::stof(require_arg(i, "--saturation"));
        } else if (arg == "--gamma") {
            opts.adjust.gamma = std::stof(require_arg(i, "--gamma"));
        } else if (arg == "--hue") {
            opts.adjust.hue_shift = std::stof(require_arg(i, "--hue"));
        } else if (arg == "--sharpen") {
            opts.adjust.sharpen = std::stof(require_arg(i, "--sharpen"));
        } else if (arg == "--edge-darken") {
            opts.adjust.edge_darken = std::clamp(std::stof(require_arg(i, "--edge-darken")), 0.0f, 2.0f);
        } else if (arg == "--dark-preserve") {
            opts.dark_preserve = std::clamp(std::stof(require_arg(i, "--dark-preserve")), 0.0f, 1.0f);
        } else if (arg == "--blur") {
            opts.adjust.blur = std::stof(require_arg(i, "--blur"));
        } else if (arg == "--alpha-threshold") {
            opts.adjust.alpha_threshold = static_cast<uint8_t>(std::clamp(std::stoi(require_arg(i, "--alpha-threshold")), 0, 255));
        } else if (arg == "--outline") {
            opts.add_outline = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                auto parsed = bitsmap::parse_palette_hex(argv[i + 1]);
                if (!parsed.empty()) {
                    opts.outline_color = parsed[0];
                    ++i;
                }
            }
        } else if (arg == "--outline-mode") {
            std::string v = to_lower(require_arg(i, "--outline-mode"));
            opts.add_outline = true;
            if (v == "alpha" || v == "sprite") opts.outline_mode = bitsmap::OutlineMode::Alpha;
            else if (v == "edge" || v == "ink") opts.outline_mode = bitsmap::OutlineMode::Edge;
            else if (v == "selout" || v == "sel-out" || v == "tinted") opts.outline_mode = bitsmap::OutlineMode::SelOut;
            else {
                std::cerr << "[ERROR] Unknown outline mode: " << v << " (use alpha, edge, or selout)\n";
                return 1;
            }
        } else if (arg == "--outline-threshold") {
            opts.outline_threshold = std::clamp(std::stof(require_arg(i, "--outline-threshold")), 0.04f, 0.80f);
        } else if (arg == "--scale") {
            opts.export_scale = std::clamp(std::stoi(require_arg(i, "--scale")), 1, 32);
        } else if (!arg.empty() && arg[0] != '-' && input_path.empty()) {
            input_path = arg;
        } else {
            std::cerr << "[ERROR] Unrecognized argument: " << arg << "\n";
            return 1;
        }
    }

    // Procedural gradient mode (no input image required)
    if (opts.source_mode != bitsmap::SourceMode::Image) {
        if (output_path.empty()) output_path = "gradient_pixel.png";
        auto t0 = std::chrono::steady_clock::now();
        bitsmap::ProcessOptions run_opts = opts;
        if (indexed_png) run_opts.export_scale = 1;
        bitsmap::ProcessResult res = bitsmap::generate_gradient(run_opts);
        auto t1 = std::chrono::steady_clock::now();
        if (!res.ok || res.output.empty()) {
            std::cerr << "[ERROR] Gradient generation failed: " << res.error << "\n";
            return 1;
        }
        std::vector<uint8_t> png = indexed_png
            ? bitsmap_app::encode_png_indexed(res.indexed.data(), res.output.pixels.data(),
                                              res.grid_w, res.grid_h, res.palette, opts.export_scale)
            : bitsmap_app::encode_png_rgba(res.output.pixels.data(), res.output.width, res.output.height);
        if (!write_binary_file(output_path, png.data(), png.size())) {
            std::cerr << "[ERROR] Failed to write PNG: " << output_path.string() << "\n";
            return 1;
        }
        if (!export_pal_path.empty()) {
            std::string ext = to_lower(export_pal_path.extension().string());
            std::string pal_txt = (ext == ".gpl")
                ? bitsmap::export_palette_gpl(res.palette, export_pal_path.stem().string())
                : bitsmap::export_palette_hex(res.palette);
            write_binary_file(export_pal_path, reinterpret_cast<const uint8_t*>(pal_txt.data()), pal_txt.size());
        }
        if (!export_hdr_path.empty()) {
            std::string sym = symbol_name.empty() ? output_path.stem().string() : symbol_name;
            std::string hdr = bitsmap::export_c_header(res, sym);
            write_binary_file(export_hdr_path, reinterpret_cast<const uint8_t*>(hdr.data()), hdr.size());
        }
        if (!quiet) {
            double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
            int out_w = indexed_png ? (res.grid_w * std::clamp(opts.export_scale, 1, 32)) : res.output.width;
            int out_h = indexed_png ? (res.grid_h * std::clamp(opts.export_scale, 1, 32)) : res.output.height;
            std::printf("[OK] gradient -> %s (%s, grid %dx%d, out %dx%d, %zu colors, %.1f ms)\n",
                        output_path.string().c_str(),
                        indexed_png ? "PLTE" : "RGBA",
                        res.grid_w, res.grid_h,
                        out_w, out_h,
                        res.palette.size(), ms);
        }
        return 0;
    }

    if (input_path.empty()) {
        std::cerr << "[ERROR] No input file or directory specified. Run with --help for usage.\n";
        return 1;
    }

    if (!fs::exists(input_path)) {
        std::cerr << "[ERROR] Input path does not exist: " << input_path.string() << "\n";
        return 1;
    }

    // Batch directory mode
    if (fs::is_directory(input_path)) {
        fs::path out_dir = output_path.empty() ? (input_path / "bitsmap_out") : output_path;
        std::error_code ec;
        fs::create_directories(out_dir, ec);

        int ok_cnt = 0;
        int fail_cnt = 0;
        for (const auto& entry : fs::directory_iterator(input_path)) {
            if (!entry.is_regular_file()) continue;
            if (!is_supported_image_ext(entry.path())) continue;
            fs::path dst = out_dir / (entry.path().stem().string() + ".png");
            if (process_single_file(entry.path(), dst, opts, {}, {}, {}, indexed_png, quiet)) ++ok_cnt;
            else ++fail_cnt;
        }
        if (!quiet) {
            std::printf("Batch complete: %d succeeded, %d failed (output: %s)\n",
                        ok_cnt, fail_cnt, out_dir.string().c_str());
        }
        return (fail_cnt > 0 && ok_cnt == 0) ? 1 : 0;
    }

    // Single file mode
    if (output_path.empty()) {
        output_path = input_path.parent_path() / (input_path.stem().string() + "_pixel.png");
    }
    return process_single_file(input_path, output_path, opts, export_pal_path, export_hdr_path, symbol_name, indexed_png, quiet) ? 0 : 1;
}
