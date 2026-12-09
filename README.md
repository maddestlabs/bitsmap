# Bitsmap

**Fast, zero-dependency C++20 retro pixel-art converter, dithering engine, and AI pixel-grid snapper — available as a single-file C++ header (`eatsbits`), native CLI, desktop studio, and 100% client-side WebAssembly web app.**

Bitsmap turns high-resolution artwork, photographs, 3D renders, procedural gradients, and messy AI-generated "faux pixel art" into crisp, grid-aligned, palette-mapped retro bitmaps.

---

## Highlights

- **AI Pixel-Grid Alignment (Grid Snap)** — Detects the underlying pixel lattice in off-grid or AI-generated sprites via horizontal/vertical edge-energy profiles, snaps drifted cell boundaries, and eliminates stray sub-pixels ("mixels").
- **Flexible Downscaling & Sampling** — Uniform pixelation or exact target resolution with Nearest, Box/Area, Cluster-Mode, and Auto-Grid-Snap modes, plus sub-pixel X/Y sampling offsets to rescue thin lines.
- **Perceptual Oklab Palette Quantization** — Automatic palette extraction via Oklab K-means++ or Median Cut, plus built-in retro hardware palettes (Game Boy, NES, CGA, C64, PICO-8, DB16, Sweetie 16, Endesga 32, Doom, 1-Bit) and `.hex` / `.gpl` / `.pal` import/export.
- **Ordered & Error-Diffusion Dithering** — Bayer (2×2, 4×4, 8×8), Clustered-dot (4×4, 8×8), Blue Noise, Floyd-Steinberg, Atkinson (classic 1-bit Mac), Sierra Lite, and Stucki, with adjustable strength and Oklab/Redmean/RGB color distance.
- **Procedural Dithered Gradients** — Switch source mode to Linear or Radial multi-stop gradients to generate retro dithered backdrops and ramps directly.
- **Single-Header Library (`eatsbits`)** — Pure C++20 with zero external dependencies (`single_include/bitsmap.hpp`), designed to drop directly into game engines, tools, and larger editors like **EatsPixel**.
- **Native Studio, CLI & 100% Private Web App** — Tiny standalone native GUI (`GLFW + OpenGL + Clay`), zero-dep console CLI for batch pipelines, and Emscripten WASM web app where images never leave your device.

---

## Planned Targets

| Target | Output | Purpose |
|---|---|---|
| `single_include/bitsmap.hpp` | Single-file C++20 header | Drop-in `stb`-style library (`#define BITSMAP_IMPLEMENTATION`) |
| `bitsmap` (Native) | Standalone GUI executable (~500 KB) | Live split-wipe preview, zoom/pan, drag-and-drop, PNG/palette export |
| `bitsmap` (Web / WASM) | `dist-web/index.{html,js,wasm}` | 100% client-side browser studio (GitHub Pages / itch.io HTML5) |
| `bitsmap-cli` | Standalone console executable (~250 KB) | Batch conversion & game-asset build pipelines |

---

## Single-File Header Usage (`eatsbits`)

Generated from `include/bitsmap/*` and `src/core/*` via `python tools/amalgamate.py`:

```cpp
// In ONE .cpp file:
#define BITSMAP_IMPLEMENTATION
#include "bitsmap.hpp"

// Anywhere in your app (e.g., EatsPixel or a game asset pipeline):
bitsmap::ProcessOptions opts = bitsmap::make_process_options(bitsmap::ProcessPreset::AiGridSnap);
opts.max_colors = 16;
opts.dither = bitsmap::DitherMode::Bayer4x4;

bitsmap::ProcessResult res = bitsmap::process_rgba(rgba_pixels, width, height, opts);
```

---

## Quick Start (Once Core & App Are Implemented)

```powershell
# Desktop GUI
.\build.ps1 -Amalgamate

# Console CLI
.\build-cli.ps1 -Amalgamate

# WebAssembly (Emscripten)
.\build-web.ps1 -Amalgamate
```

---

## Documentation

- [Architecture & Pipeline](docs/ARCHITECTURE.md) — Deep dive into the 6-stage C++20 processing pipeline, AI grid-snapper algorithm, single-header design, and native/WASM/CLI targets.
- [Roadmap](docs/ROADMAP.md) — Milestones from v0.1 core & single-header through GUI/WASM launch, advanced dithering, and `EatsPixel` integration.
