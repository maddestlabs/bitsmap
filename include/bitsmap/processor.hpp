#pragma once

#include "bitsmap/palettes.hpp"
#include "bitsmap/types.hpp"

namespace bitsmap {

// Build a curated starting configuration for common pixel-art workflows.
ProcessOptions make_process_options(ProcessPreset preset);

// Run the full Bitsmap pipeline on an RGBA8 image buffer.
ProcessResult process_rgba(const uint8_t* rgba, int width, int height, const ProcessOptions& opts);

// Generate a procedural gradient and run it through the palette + dither pipeline.
ProcessResult generate_gradient(const ProcessOptions& opts);

// Export the native-grid indexed pixel art & palette as a C/C++ header byte array (for GB/NES/GBA/homebrew).
std::string export_c_header(const ProcessResult& res, const std::string& symbol_name = "sprite");

} // namespace bitsmap
