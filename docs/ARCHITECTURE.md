# Bitsmap Architecture & Pipeline

Bitsmap follows the same zero-bloat, single-header-first architecture pioneered by **EatsTrace**: one pure C++20 core (`include/bitsmap/*` + `src/core/*`) amalgamated into `single_include/bitsmap.hpp` and shared across the native GUI, WebAssembly web app, CLI, and external C++ hosts (such as **EatsPixel**).

---

## 1. Repository Layout

```text
bitsmap/
├── include/bitsmap/        # Modular public C++20 headers (source of truth)
│   ├── types.hpp           # Enums, options structs, ImageRGBA, ProcessResult
│   ├── palettes.hpp        # Built-in palettes & .hex / .gpl / .pal I/O
│   └── processor.hpp       # Top-level process_rgba() & generate_gradient() API
├── src/
│   ├── core/               # Core pipeline implementation (zero dependencies)
│   │   ├── bitsmap_impl.cpp # Dogfoods single_include/bitsmap.hpp
│   │   ├── palettes.cpp    # Built-in palettes + Oklab / Median-Cut quantizers
│   │   ├── grid_snap.cpp   # Edge-profile lattice detection & pixel-grid snapping
│   │   ├── dither.cpp      # Ordered, blue-noise, and error-diffusion dithering
│   │   └── processor.cpp   # Pre-adjustments, downsampling, gradients, post-FX
│   ├── cli/                # Standalone batch CLI (bitsmap-cli)
│   └── app/                # Native + WASM GUI studio (GLFW + OpenGL + Clay)
├── single_include/
│   └── bitsmap.hpp         # Generated stb-style single-file header
├── third_party/
│   ├── clay/               # Single-header UI layout library
│   └── stb/                # stb_image.h (+ stb_image_write.h for CLI/App I/O)
├── tools/
│   └── amalgamate.py       # Generates single_include/bitsmap.hpp
└── web/
    └── app_shell.html      # Emscripten HTML5 shell (drag/drop, paste, download)
```

> **Design rule:** `src/core/` never includes `stb_image`, `stb_image_write`, `GLFW`, `OpenGL`, or `Clay`. It operates purely on raw `RGBA8` buffers and standard C++20 so `single_include/bitsmap.hpp` stays 100% dependency-free.

---

## 2. Six-Stage Processing Pipeline

```mermaid
flowchart LR
    A["1. Source\n(RGBA Image or\nProcedural Gradient)"] --> B["2. Pre-Adjust\n(Exposure, Contrast,\nSat, Gamma, Blur/Sharpen)"]
    B --> C["3. Resample / Grid Snap\n(Nearest, Box, Cluster,\nor Auto-Grid Snap)"]
    C --> D["4. Palette Resolve\n(Oklab K-means++, Median-Cut,\nBuilt-in, or Locked Palette)"]
    D --> E["5. Dither & Map\n(Bayer, Cluster, Blue Noise,\nFloyd-Steinberg, Atkinson)"]
    E --> F["6. Post-FX & Output\n(Alpha Threshold, 1px Outline,\nIndexed + Integer Upscale)"]
```

### Stage 1 — Source Acquisition
- **Image mode:** Accepts any `RGBA8` buffer.
- **Gradient mode:** Generates a linear or radial multi-stop gradient at `(gradient.width, gradient.height)` in perceptual Oklab or linear RGB interpolation, feeding directly into Stage 4/5.

### Stage 2 — Pre-Processing Adjustments
- Brightness, contrast, gamma, saturation, and hue shift.
- Optional Gaussian pre-blur (suppresses JPEG noise / high-frequency detail before downscaling) or unsharp-mask sharpening (accentuates edges prior to pixelation).
- Alpha binarization via `alpha_threshold` for crisp sprite silhouettes.

### Stage 3 — Resampling & AI Pixel-Grid Alignment (`grid_snap.cpp`)
Supports two families of spatial reduction:
1. **Standard Downscaling:**
   - `Nearest` (point sampling with sub-pixel `x_offset` / `y_offset` nudging).
   - `BoxArea` (clean area averaging for photos and 3D renders).
   - `ClusterMode` (dominant/most-frequent color per block to preserve hard sprite outlines).
2. **Auto-Grid Snap (`SamplingMode::AutoGridSnap`):**
   Inspired by lattice-recovery algorithms such as `spritefusion-pixel-snapper`, designed to repair AI-generated "faux pixel art" suffering from uneven pixel sizes, anti-aliased bleed, and drift:
   - **Edge-energy projection:** Compute Sobel/gradient magnitudes and project them onto 1D horizontal ($E_x$) and vertical ($E_y$) profiles.
   - **Period estimation:** Estimate the dominant cell pitch $(s_x, s_y)$ via autocorrelation / harmonic peak scoring within `[min_cell_size, max_cell_size]`.
   - **Snapped lattice cuts:** Walk across $X$ and $Y$ using dynamic programming / local peak snapping within `snap_tolerance` so slightly drifted AI "pixels" still land on clean cell boundaries.
   - **Cell color voting:** Within each snapped cell (ignoring 1px anti-aliased borders when cells are large enough), pick the dominant Oklab color cluster so thin outlines are not washed out by averaging.

### Stage 4 — Perceptual Palette Resolution (`palettes.cpp`)
- **AutoOklab:** K-means++ clustering in Oklab space (matching human lightness and chroma perception).
- **AutoMedianCut:** Fast classic median-cut box splitting for large color counts (32–256 colors).
- **Builtin / Custom:** Locks output to curated hardware palettes or user-imported `.hex` / `.gpl` / `.pal` files.

### Stage 5 — Dithering & Color Mapping (`dither.cpp`)
- **Ordered dithering:** Bayer 2×2, 4×4, 8×8, Clustered-dot 4×4 / 8×8, and tileable 64×64 Blue Noise threshold maps with tunable `dither_strength`.
- **Error diffusion:** Floyd-Steinberg, Atkinson (6/8 diffusion — preserves crisp highlights/shadows for 1-bit art), Sierra Lite, and Stucki with serpentine scanning to prevent diagonal artifacts.
- **Color distance:** Selectable `Oklab` (highest perceptual quality), `Redmean`, or `RGB`.

### Stage 6 — Post-Processing & Output
- Optional 1-pixel sprite outline around opaque regions.
- Produces both:
  - `indexed`: 1-byte-per-pixel palette indices at native `(grid_w, grid_h)`.
  - `output`: `RGBA8` image at native 1× or integer-upscaled (`export_scale` = 2×, 4×, 8×) for crisp viewing/sharing.

---

## 3. Native & WebAssembly Studio UI

Reuses the exact `GLFW + OpenGL/GLES2 + Clay + Terminus 8×16 bitmap font` shell proven in EatsTrace:
- **Zero-copy split-wipe viewport:** Original raster texture on the left, live `GL_NEAREST` pixel-art texture on the right, with zoom/pan and optional pixel-grid overlay at high zoom.
- **Live palette strip:** Displays resolved palette swatches with click-to-inspect / lock support.
- **Instant feedback:** Most conversions complete in 1–15 ms in native C++20 and WASM, enabling smooth real-time slider dragging.
