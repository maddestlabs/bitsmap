#pragma once

#include "bitsmap/types.hpp"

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
