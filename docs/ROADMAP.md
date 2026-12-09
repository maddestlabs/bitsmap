# Bitsmap Roadmap

## v0.1 — Core Pipeline & Single-Header Library (`eatsbits`)
- [x] Scaffold repository structure, CMake targets, build scripts, and amalgamation tool.
- [x] Define public C++20 API (`types.hpp`, `palettes.hpp`, `processor.hpp`).
- [x] Implement Oklab color space utilities, K-means++ & Median-Cut quantizers, and built-in retro palettes (`palettes.cpp`).
- [x] Implement `.hex`, `.gpl`, and JASC `.pal` palette parsers & exporters.
- [x] Implement pre-adjustments, standard downsamplers (Nearest, Box/Area, Cluster), and procedural linear/radial gradients (`processor.cpp`).
- [x] Implement ordered dithering (Bayer 2×2/4×4/8×8, Clustered 4×4/8×8, Blue Noise) and error-diffusion dithering (Floyd-Steinberg, Atkinson, Sierra Lite, Stucki) (`dither.cpp`).
- [x] Implement AI Pixel-Grid Alignment (`AutoGridSnap`) via edge-energy projection, pitch estimation, and snapped lattice voting (`grid_snap.cpp`).
- [x] Generate and dogfood `single_include/bitsmap.hpp`.

## v0.2 — Native GUI Studio (`bitsmap`) & CLI (`bitsmap-cli`)
- [x] Zero-dependency RGBA8 PNG encoder (`src/app/png_writer.hpp`).
- [x] Port the `GLFW + OpenGL + Clay` studio shell from EatsTrace:
  - Live split-wipe preview with `GL_NEAREST` output texture and optional pixel-grid overlay.
  - Preset bar (`Retro Pixel`, `AI Grid Snap`, `Game Boy`, `1-Bit Mac`, `Dither Gradient`).
  - Source mode switcher (`Image`, `Linear Gradient`, `Radial Gradient`).
  - Drag-and-drop for both images and `.hex`/`.gpl`/`.pal` palettes.
  - Save PNG (1×, 2×, 4×, or 8× integer-scaled) and Export Palette (`.hex` / `.gpl`).
- [x] Copy PNG to clipboard.
- [x] Build `bitsmap-cli` with preset flags, palette file loading, directory batch processing, and export-scale options.

## v0.3 — WebAssembly Studio & itch.io / GitHub Pages Release
- [x] Build and verify Emscripten WASM target (`build-web.ps1` → `dist-web/`).
- [x] Add browser PNG/palette download, clipboard paste, drag-and-drop palette loading, and mobile touch/pinch-zoom bridge.
- [ ] Publish standalone HTML5 web studio (GitHub Pages + itch.io embed) and native desktop releases.

## v0.4 — Advanced Retro Formats & `EatsPixel` Integration
- [x] True indexed-color PNG (PLTE + tRNS chunk) export and C/C++ header byte-array export for retro homebrew (GB/NES/GBA/PICO-8).
- [ ] Interactive color-picker palette slot mapping (PixaTool-style) and palette lightness-remapping mode.
- [ ] Integrate `single_include/bitsmap.hpp` directly as a filter/layer module inside **EatsPixel**.
- [ ] Explore sibling `eatsbits` single-header tools using the same template (`CRT/Scanline`, `Normal/Roughness Map`, `ASCII/ANSI`).
