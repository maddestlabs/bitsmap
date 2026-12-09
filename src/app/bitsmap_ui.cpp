#include "bitsmap_ui.hpp"
#include "terminus_aa_font.hpp"

#define CLAY_IMPLEMENTATION
#include "clay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#if defined(__EMSCRIPTEN__)
#include <GL/gl.h>
#else
#if defined(_WIN32)
#include <GL/gl.h>
#elif defined(__APPLE__)
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif
#endif

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace bitsmap_app {

namespace font = eatstrace_app::font;

namespace {

// Dark studio palette (matching EatsTrace aesthetic)
constexpr Clay_Color kColBg        = { 18,  20,  26, 255 };
constexpr Clay_Color kColTopbar    = { 24,  27,  36, 255 };
constexpr Clay_Color kColPanel     = { 26,  30,  40, 255 };
constexpr Clay_Color kColCard      = { 35,  40,  53, 255 };
constexpr Clay_Color kColCardHover = { 48,  55,  72, 255 };
constexpr Clay_Color kColBorder    = { 54,  62,  82, 255 };
constexpr Clay_Color kColAccent    = { 86, 156, 246, 255 };
constexpr Clay_Color kColAccentHi  = {112, 176, 255, 255 };
constexpr Clay_Color kColAccentBg  = { 38,  66, 108, 255 };
constexpr Clay_Color kColGreen     = { 72, 186, 128, 255 };
constexpr Clay_Color kColGreenBg   = { 30,  72,  52, 255 };
constexpr Clay_Color kColText      = {232, 236, 244, 255 };
constexpr Clay_Color kColMuted     = {146, 156, 176, 255 };
constexpr Clay_Color kColTrack     = { 19,  22,  29, 255 };

constexpr int kCanvasCustomTag = 1;

Clay_Dimensions measure_text_terminus(Clay_StringSlice text, Clay_TextElementConfig* cfg, void* /*userData*/) {
    const float scale = (cfg && cfg->fontSize > 0) ? (static_cast<float>(cfg->fontSize) / 16.0f) : 1.0f;
    const float spacing = (cfg ? static_cast<float>(cfg->letterSpacing) : 0.0f);
    const float adv = static_cast<float>(font::kAdvanceX) * scale;
    const float w = text.length > 0
        ? (static_cast<float>(text.length) * (adv + spacing) - spacing)
        : 0.0f;
    return { w, static_cast<float>(font::kGlyphH) * scale };
}

void clay_error_handler(Clay_ErrorData err) {
    std::fprintf(stderr, "[Clay] %.*s\n", err.errorText.length, err.errorText.chars);
}

struct UIVertex {
    float x, y;
    float u, v;
    uint8_t r, g, b, a;
};

struct UIBatch {
    std::vector<UIVertex> verts;

    void clear() { verts.clear(); }

    void push_tri(float x0, float y0, float x1, float y1, float x2, float y2, Clay_Color c) {
        const uint8_t r = static_cast<uint8_t>(c.r);
        const uint8_t g = static_cast<uint8_t>(c.g);
        const uint8_t b = static_cast<uint8_t>(c.b);
        const uint8_t a = static_cast<uint8_t>(c.a);
        verts.push_back({ x0, y0, 0.0f, 0.0f, r, g, b, a });
        verts.push_back({ x1, y1, 0.0f, 0.0f, r, g, b, a });
        verts.push_back({ x2, y2, 0.0f, 0.0f, r, g, b, a });
    }

    void push_quad(float x, float y, float w, float h, Clay_Color c,
                   float u0 = 0.0f, float v0 = 0.0f, float u1 = 0.0f, float v1 = 0.0f) {
        if (w <= 0.0f || h <= 0.0f || c.a <= 0.0f) return;
        const uint8_t r = static_cast<uint8_t>(c.r);
        const uint8_t g = static_cast<uint8_t>(c.g);
        const uint8_t b = static_cast<uint8_t>(c.b);
        const uint8_t a = static_cast<uint8_t>(c.a);
        const float x1 = x + w;
        const float y1 = y + h;
        verts.push_back({ x,  y,  u0, v0, r, g, b, a });
        verts.push_back({ x1, y,  u1, v0, r, g, b, a });
        verts.push_back({ x1, y1, u1, v1, r, g, b, a });
        verts.push_back({ x,  y,  u0, v0, r, g, b, a });
        verts.push_back({ x1, y1, u1, v1, r, g, b, a });
        verts.push_back({ x,  y1, u0, v1, r, g, b, a });
    }

    void push_rounded_rect(float x, float y, float w, float h, float rad, Clay_Color c) {
        if (w <= 0.0f || h <= 0.0f || c.a <= 0.0f) return;
        rad = std::min(rad, std::min(w * 0.5f, h * 0.5f));
        if (rad < 1.0f) {
            push_quad(x, y, w, h, c);
            return;
        }
        constexpr int kSegs = 4;
        constexpr float kHalfPi = 1.57079632679f;
        float ring_x[4 * (kSegs + 1)];
        float ring_y[4 * (kSegs + 1)];
        int count = 0;
        for (int i = 0; i <= kSegs; ++i) {
            const float a = -kHalfPi + (static_cast<float>(i) / kSegs) * kHalfPi;
            ring_x[count] = x + w - rad + std::cos(a) * rad;
            ring_y[count] = y + rad + std::sin(a) * rad;
            ++count;
        }
        for (int i = 0; i <= kSegs; ++i) {
            const float a = (static_cast<float>(i) / kSegs) * kHalfPi;
            ring_x[count] = x + w - rad + std::cos(a) * rad;
            ring_y[count] = y + h - rad + std::sin(a) * rad;
            ++count;
        }
        for (int i = 0; i <= kSegs; ++i) {
            const float a = kHalfPi + (static_cast<float>(i) / kSegs) * kHalfPi;
            ring_x[count] = x + rad + std::cos(a) * rad;
            ring_y[count] = y + h - rad + std::sin(a) * rad;
            ++count;
        }
        for (int i = 0; i <= kSegs; ++i) {
            const float a = 2.0f * kHalfPi + (static_cast<float>(i) / kSegs) * kHalfPi;
            ring_x[count] = x + rad + std::cos(a) * rad;
            ring_y[count] = y + rad + std::sin(a) * rad;
            ++count;
        }
        const float cx = x + w * 0.5f;
        const float cy = y + h * 0.5f;
        for (int i = 0; i < count; ++i) {
            const int next = (i + 1) % count;
            push_tri(cx, cy, ring_x[i], ring_y[i], ring_x[next], ring_y[next], c);
        }
    }

    void push_border(float x, float y, float w, float h, float bw, Clay_Color c) {
        if (bw <= 0.0f || c.a <= 0.0f) return;
        push_quad(x, y, w, bw, c);
        push_quad(x, y + h - bw, w, bw, c);
        push_quad(x, y, bw, h, c);
        push_quad(x + w - bw, y, bw, h, c);
    }

    void push_text_atlas(const char* chars, int len, float x, float y, float font_size, float spacing, Clay_Color c) {
        if (!chars || len <= 0 || c.a <= 0.0f) return;
        const float scale = (font_size > 0.0f) ? (font_size / 16.0f) : 1.0f;
        const float gw = static_cast<float>(font::kGlyphW) * scale;
        const float gh = static_cast<float>(font::kGlyphH) * scale;
        const float adv = static_cast<float>(font::kAdvanceX) * scale;
        const float inv_w = 1.0f / static_cast<float>(font::kAtlasW);
        const float inv_h = 1.0f / static_cast<float>(font::kAtlasH);
        float cursor_x = std::floor(x);
        const float base_y = std::floor(y);
        for (int i = 0; i < len; ++i) {
            const int ch = static_cast<int>(static_cast<uint8_t>(chars[i]));
            if (ch > font::kFirstChar && ch <= font::kLastChar) {
                const int idx = ch - font::kFirstChar;
                const int col = idx % font::kCols;
                const int row = idx / font::kCols;
                const float u0 = static_cast<float>(col * font::kCellW + font::kPad) * inv_w;
                const float v0 = static_cast<float>(row * font::kCellH + font::kPad) * inv_h;
                const float u1 = static_cast<float>(col * font::kCellW + font::kPad + font::kGlyphW) * inv_w;
                const float v1 = static_cast<float>(row * font::kCellH + font::kPad + font::kGlyphH) * inv_h;
                push_quad(std::floor(cursor_x), base_y, gw, gh, c, u0, v0, u1, v1);
            }
            cursor_x += adv + spacing;
        }
    }

    void flush(uint32_t texture_id = 0) {
        if (verts.empty()) return;
        if (texture_id != 0) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, texture_id);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2, GL_FLOAT, sizeof(UIVertex), &verts[0].u);
        } else {
            glDisable(GL_TEXTURE_2D);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glVertexPointer(2, GL_FLOAT, sizeof(UIVertex), &verts[0].x);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(UIVertex), &verts[0].r);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
        glDisableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);
        if (texture_id != 0) {
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glBindTexture(GL_TEXTURE_2D, 0);
            glDisable(GL_TEXTURE_2D);
        }
        verts.clear();
    }
};

UIBatch g_solid_batch;
UIBatch g_text_batch;

inline bool pt_in_box(float px, float py, Clay_BoundingBox b) {
    return px >= b.x && px <= b.x + b.width && py >= b.y && py <= b.y + b.height;
}

inline Clay_String make_clay_str(std::vector<std::string>& pool, std::string s) {
    pool.push_back(std::move(s));
    const std::string& ref = pool.back();
    return Clay_String{ false, static_cast<int32_t>(ref.size()), ref.c_str() };
}

const char* dither_mode_name(bitsmap::DitherMode m) {
    switch (m) {
        case bitsmap::DitherMode::None:           return "NONE";
        case bitsmap::DitherMode::Bayer2x2:       return "BAYER 2x2";
        case bitsmap::DitherMode::Bayer4x4:       return "BAYER 4x4";
        case bitsmap::DitherMode::Bayer8x8:       return "BAYER 8x8";
        case bitsmap::DitherMode::Cluster4x4:     return "CLUSTER 4x4";
        case bitsmap::DitherMode::Cluster8x8:     return "CLUSTER 8x8";
        case bitsmap::DitherMode::BlueNoise:      return "BLUE NOISE";
        case bitsmap::DitherMode::FloydSteinberg: return "FLOYD-STEIN";
        case bitsmap::DitherMode::Atkinson:       return "ATKINSON";
        case bitsmap::DitherMode::SierraLite:     return "SIERRA LITE";
        case bitsmap::DitherMode::Stucki:         return "STUCKI";
        default:                                  return "NONE";
    }
}

constexpr int kDitherModeCount = 11;
constexpr int kBuiltinPaletteCount = 12;
constexpr int kPresetCount = 5;

const char* preset_short_name(bitsmap::ProcessPreset p) {
    switch (p) {
        case bitsmap::ProcessPreset::RetroPixel:     return "RETRO";
        case bitsmap::ProcessPreset::AiGridSnap:     return "AI SNAP";
        case bitsmap::ProcessPreset::GameBoy:        return "GAME BOY";
        case bitsmap::ProcessPreset::OneBitMac:      return "1-BIT MAC";
        case bitsmap::ProcessPreset::DitherGradient: return "GRADIENT";
        default:                                     return "RETRO";
    }
}

enum SliderId : int {
    SL_PIXEL_SIZE = 0,
    SL_X_OFFSET,
    SL_Y_OFFSET,
    SL_DARK_PRESERVE,
    SL_MIN_CELL,
    SL_MAX_CELL,
    SL_SNAP_TOL,
    SL_MAX_COLORS,
    SL_DITHER_STR,
    SL_CONTRAST,
    SL_SATURATION,
    SL_SHARPEN,
    SL_EDGE_DARKEN,
    SL_OUTLINE_THRESH,
    SL_GRAD_ANGLE
};

} // namespace

BitsmapUI::BitsmapUI() {
    const uint32_t mem_size = Clay_MinMemorySize();
    clay_memory_.resize(mem_size);
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(mem_size, clay_memory_.data());
    Clay_Initialize(arena, Clay_Dimensions{ 1320.0f, 840.0f }, Clay_ErrorHandler{ clay_error_handler, nullptr });
    Clay_SetMeasureTextFunction(measure_text_terminus, nullptr);
    clay_initialized_ = true;
}

BitsmapUI::~BitsmapUI() {
    shutdown_gl();
}

void BitsmapUI::init_gl() {
    if (gl_initialized_) return;

    glGenTextures(1, &src_tex_);
    glBindTexture(GL_TEXTURE_2D, src_tex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &out_tex_);
    glBindTexture(GL_TEXTURE_2D, out_tex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // Unpack 4-bit AA Terminus font atlas (160x120)
    constexpr int kAtlasW = font::kAtlasW;
    constexpr int kAtlasH = font::kAtlasH;
    constexpr int kPixels = kAtlasW * kAtlasH;
    std::vector<uint8_t> atlas(static_cast<size_t>(kPixels) * 4, 255);
    for (int i = 0; i < kPixels; i += 2) {
        const uint8_t packed = font::kTerminusAtlas4Bit[i / 2];
        atlas[static_cast<size_t>(i) * 4 + 3]     = static_cast<uint8_t>((packed & 0x0Fu) * 17u);
        atlas[static_cast<size_t>(i + 1) * 4 + 3] = static_cast<uint8_t>((packed >> 4) * 17u);
    }
    glGenTextures(1, &font_tex_);
    glBindTexture(GL_TEXTURE_2D, font_tex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kAtlasW, kAtlasH, 0, GL_RGBA, GL_UNSIGNED_BYTE, atlas.data());

    // 2x2 repeating dark checkerboard
    const uint8_t checker_px[16] = {
        26, 30, 38, 255,   35, 40, 52, 255,
        35, 40, 52, 255,   26, 30, 38, 255
    };
    glGenTextures(1, &checker_tex_);
    glBindTexture(GL_TEXTURE_2D, checker_tex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, checker_px);

    glBindTexture(GL_TEXTURE_2D, 0);
    gl_initialized_ = true;
}

void BitsmapUI::shutdown_gl() {
    if (gl_initialized_) {
        if (src_tex_ != 0)     { glDeleteTextures(1, &src_tex_);     src_tex_ = 0; }
        if (out_tex_ != 0)     { glDeleteTextures(1, &out_tex_);     out_tex_ = 0; }
        if (font_tex_ != 0)    { glDeleteTextures(1, &font_tex_);    font_tex_ = 0; }
        if (checker_tex_ != 0) { glDeleteTextures(1, &checker_tex_); checker_tex_ = 0; }
    }
    gl_initialized_ = false;
}

bool BitsmapUI::poll_action(UIAction& out) {
    if (actions_.empty()) return false;
    out = actions_.front();
    actions_.pop();
    return true;
}

void BitsmapUI::upload_textures(AppState& state) {
    if (!gl_initialized_) return;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    if (state.src_texture_dirty && !state.rgba.empty() && state.image_w > 0 && state.image_h > 0) {
        glBindTexture(GL_TEXTURE_2D, src_tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, state.image_w, state.image_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, state.rgba.data());
        state.src_texture_dirty = false;
    }

    if (state.out_texture_dirty && state.result.ok && !state.result.output.empty()) {
        glBindTexture(GL_TEXTURE_2D, out_tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                     state.result.output.width, state.result.output.height,
                     0, GL_RGBA, GL_UNSIGNED_BYTE, state.result.output.pixels.data());
        state.out_texture_dirty = false;
    }

    glBindTexture(GL_TEXTURE_2D, 0);
}

void BitsmapUI::render_canvas_viewport(AppState& state, float x, float y, float w, float h, float fb_h) {
    if (w <= 2.0f || h <= 2.0f) return;

    auto set_scissor = [&](float sx, float sy, float sw, float sh) {
        int ix = std::max(0, static_cast<int>(std::floor(sx)));
        int iy = std::max(0, static_cast<int>(std::floor(fb_h - (sy + sh))));
        int iw = std::max(0, static_cast<int>(std::ceil(sw)));
        int ih = std::max(0, static_cast<int>(std::ceil(sh)));
        glScissor(ix, iy, iw, ih);
    };

    glEnable(GL_SCISSOR_TEST);
    set_scissor(x, y, w, h);

    // 1. Background checkerboard
    UIBatch bg;
    const float tile = 24.0f;
    bg.push_quad(x, y, w, h, { 255, 255, 255, 255 }, 0.0f, 0.0f, w / tile, h / tile);
    bg.flush(checker_tex_);

    // Determine display aspect ratio
    int disp_w = (state.opts.source_mode == bitsmap::SourceMode::Image && state.image_w > 0)
        ? state.image_w : (state.result.ok ? state.result.grid_w : 128);
    int disp_h = (state.opts.source_mode == bitsmap::SourceMode::Image && state.image_h > 0)
        ? state.image_h : (state.result.ok ? state.result.grid_h : 128);
    if (disp_w <= 0) disp_w = 128;
    if (disp_h <= 0) disp_h = 128;

    const float pad = 28.0f;
    const float avail_w = std::max(32.0f, w - pad * 2.0f);
    const float avail_h = std::max(32.0f, h - pad * 2.0f);
    const float base_scale = std::min(avail_w / static_cast<float>(disp_w),
                                      avail_h / static_cast<float>(disp_h));
    const float dst_w = static_cast<float>(disp_w) * base_scale * state.zoom;
    const float dst_h = static_cast<float>(disp_h) * base_scale * state.zoom;
    const float dst_x = x + (w - dst_w) * 0.5f + state.pan_x;
    const float dst_y = y + (h - dst_h) * 0.5f + state.pan_y;

    // Subtle drop border behind artwork
    UIBatch frame;
    frame.push_quad(dst_x - 2.0f, dst_y - 2.0f, dst_w + 4.0f, dst_h + 4.0f, { 10, 12, 16, 200 });
    frame.flush(0);

    const bool has_split = (state.view_mode == ViewMode::SplitWipe) &&
                           (state.opts.source_mode == bitsmap::SourceMode::Image);
    const float split_x = x + w * state.split_pos;

    // 2. Original image (left side of split or OriginalOnly)
    if (state.opts.source_mode == bitsmap::SourceMode::Image &&
        (has_split || state.view_mode == ViewMode::OriginalOnly)) {
        if (has_split) {
            float left_w = std::max(0.0f, split_x - x);
            set_scissor(x, y, left_w, h);
        }
        UIBatch img;
        img.push_quad(dst_x, dst_y, dst_w, dst_h, { 255, 255, 255, 255 }, 0.0f, 0.0f, 1.0f, 1.0f);
        img.flush(src_tex_);
    }

    // 3. Processed pixel-art image (right side of split or PixelOnly)
    if (state.result.ok && !state.result.output.empty() &&
        state.view_mode != ViewMode::OriginalOnly) {
        if (has_split) {
            float right_w = std::max(0.0f, (x + w) - split_x);
            set_scissor(split_x, y, right_w, h);
        } else {
            set_scissor(x, y, w, h);
        }

        UIBatch pix;
        pix.push_quad(dst_x, dst_y, dst_w, dst_h, { 255, 255, 255, 255 }, 0.0f, 0.0f, 1.0f, 1.0f);
        pix.flush(out_tex_);

        // Optional pixel-grid overlay when cells are >= 4 screen pixels
        if (state.show_grid && state.result.grid_w > 0 && state.result.grid_h > 0) {
            float cell_screen_x = dst_w / static_cast<float>(state.result.grid_w);
            float cell_screen_y = dst_h / static_cast<float>(state.result.grid_h);
            if (cell_screen_x >= 4.0f && cell_screen_y >= 4.0f) {
                UIBatch grid;
                Clay_Color gcol = { 255, 255, 255, 42 };
                for (int gx = 1; gx < state.result.grid_w; ++gx) {
                    float lx = std::floor(dst_x + static_cast<float>(gx) * cell_screen_x);
                    if (lx >= x && lx <= x + w) {
                        grid.push_quad(lx, dst_y, 1.0f, dst_h, gcol);
                    }
                }
                for (int gy = 1; gy < state.result.grid_h; ++gy) {
                    float ly = std::floor(dst_y + static_cast<float>(gy) * cell_screen_y);
                    if (ly >= y && ly <= y + h) {
                        grid.push_quad(dst_x, ly, dst_w, 1.0f, gcol);
                    }
                }
                grid.flush(0);
            }
        }
    }

    // 4. Split-wipe divider & HUD badges
    set_scissor(x, y, w, h);
    if (has_split) {
        UIBatch bar;
        bar.push_quad(split_x - 1.0f, y, 2.0f, h, { 86, 156, 246, 220 });
        float handle_y = y + h * 0.5f - 18.0f;
        bar.push_rounded_rect(split_x - 10.0f, handle_y, 20.0f, 36.0f, 6.0f, kColTopbar);
        bar.push_border(split_x - 10.0f, handle_y, 20.0f, 36.0f, 1.5f, kColAccent);
        bar.push_quad(split_x - 3.0f, handle_y + 10.0f, 2.0f, 16.0f, kColText);
        bar.push_quad(split_x + 1.0f, handle_y + 10.0f, 2.0f, 16.0f, kColText);
        // Corner tags
        bar.push_rounded_rect(x + 10.0f, y + 10.0f, 74.0f, 22.0f, 4.0f, { 18, 20, 26, 200 });
        bar.push_rounded_rect(x + w - 92.0f, y + 10.0f, 82.0f, 22.0f, 4.0f, { 18, 20, 26, 200 });
        bar.flush(0);

        UIBatch tags;
        tags.push_text_atlas("ORIGINAL", 8, x + 17.0f, y + 13.0f, 13.0f, 0.0f, kColMuted);
        tags.push_text_atlas("PIXEL ART", 9, x + w - 85.0f, y + 13.0f, 13.0f, 0.0f, kColAccentHi);
        tags.flush(font_tex_);
    }

    // 5. Toast overlay
    if (state.toast_timer > 0.0 && !state.toast_text.empty()) {
        float tw = static_cast<float>(state.toast_text.size()) * 7.5f + 24.0f;
        float tx = x + (w - tw) * 0.5f;
        float ty = y + h - 42.0f;
        UIBatch tb;
        tb.push_rounded_rect(tx, ty, tw, 28.0f, 6.0f, { 24, 28, 38, 235 });
        tb.push_border(tx, ty, tw, 28.0f, 1.0f, kColAccent);
        tb.flush(0);
        UIBatch tt;
        tt.push_text_atlas(state.toast_text.c_str(), static_cast<int>(state.toast_text.size()),
                           tx + 12.0f, ty + 6.0f, 14.0f, 0.0f, kColText);
        tt.flush(font_tex_);
    }

    glDisable(GL_SCISSOR_TEST);
}

void BitsmapUI::update_and_render(AppState& state,
                                  float fb_w,
                                  float fb_h,
                                  float mouse_x,
                                  float mouse_y,
                                  bool mouse_down,
                                  bool right_down,
                                  float scroll_y,
                                  float dt) {
    if (!clay_initialized_ || !gl_initialized_) return;

    if (state.toast_timer > 0.0) {
        state.toast_timer = std::max(0.0, state.toast_timer - static_cast<double>(dt));
    }

    const bool mouse_just_pressed  = mouse_down && !prev_mouse_down_;
    const bool mouse_just_released = !mouse_down && prev_mouse_down_;
    const bool right_just_pressed  = right_down && !prev_right_down_;
    const float dx = mouse_x - prev_mouse_x_;
    const float dy = mouse_y - prev_mouse_y_;

    if (mouse_just_released) {
        active_slider_ = -1;
        dragging_split_ = false;
    }
    if (!right_down) {
        panning_canvas_ = false;
    }

    // Responsive breakpoint: < 780px switches to mobile stacked layout + tabbed bottom sheet
    const bool is_compact = (fb_w < 780.0f);
    const float btn_h        = is_compact ? 32.0f : 26.0f;
    const float pill_h       = is_compact ? 30.0f : 24.0f;
    const float track_h      = is_compact ? 22.0f : 14.0f;
    const float fill_h       = is_compact ? 14.0f : 8.0f;
    const float split_grab_r = is_compact ? 28.0f : 18.0f;

    // Canvas mouse interactions (split-wipe drag, zoom, pan)
    const Clay_BoundingBox canvas_box = { canvas_x_, canvas_y_, canvas_w_, canvas_h_ };
    const bool in_canvas = pt_in_box(mouse_x, mouse_y, canvas_box);

    if (in_canvas && std::fabs(scroll_y) > 1e-4f) {
        const float factor = (scroll_y > 0.0f) ? 1.15f : (1.0f / 1.15f);
        const float old_zoom = state.zoom;
        state.zoom = std::clamp(state.zoom * factor, 0.25f, 24.0f);
        const float ratio = state.zoom / old_zoom;
        const float cx = canvas_x_ + canvas_w_ * 0.5f;
        const float cy = canvas_y_ + canvas_h_ * 0.5f;
        state.pan_x = (state.pan_x - (mouse_x - cx)) * ratio + (mouse_x - cx);
        state.pan_y = (state.pan_y - (mouse_y - cy)) * ratio + (mouse_y - cy);
    }

    if (in_canvas && right_just_pressed) {
        panning_canvas_ = true;
    }
    if (panning_canvas_ && right_down) {
        state.pan_x += dx;
        state.pan_y += dy;
    }

    if (in_canvas && mouse_just_pressed && active_slider_ < 0 &&
        state.view_mode == ViewMode::SplitWipe &&
        state.opts.source_mode == bitsmap::SourceMode::Image) {
        const float split_x = canvas_x_ + canvas_w_ * state.split_pos;
        if (std::fabs(mouse_x - split_x) <= split_grab_r) {
            dragging_split_ = true;
        }
    }
    if (dragging_split_ && mouse_down && canvas_w_ > 1.0f) {
        state.split_pos = std::clamp((mouse_x - canvas_x_) / canvas_w_, 0.02f, 0.98f);
    }

    // Reprocess pipeline if any parameter changed
    state.reprocess_if_needed();
    upload_textures(state);

    // Prepare Clay layout for this frame
    frame_strings_.clear();
    frame_strings_.reserve(180);

    Clay_SetLayoutDimensions(Clay_Dimensions{ fb_w, fb_h });
    Clay_SetPointerState(Clay_Vector2{ mouse_x, mouse_y }, mouse_down);
    const float ui_scroll_y = (!in_canvas) ? (scroll_y * 18.0f) : 0.0f;
    Clay_UpdateScrollContainers(is_compact && active_slider_ < 0 && !dragging_split_,
                                Clay_Vector2{ 0.0f, ui_scroll_y }, dt);

    auto str = [&](std::string s) { return make_clay_str(frame_strings_, std::move(s)); };

    auto emit_button = [&](Clay_ElementId id, const char* label, bool active, bool accent_green = false) -> bool {
        const Clay_ElementData data = Clay_GetElementData(id);
        const bool hovered = data.found && pt_in_box(mouse_x, mouse_y, data.boundingBox);
        Clay_Color bg = active
            ? (accent_green ? kColGreenBg : kColAccentBg)
            : (hovered ? kColCardHover : kColCard);
        Clay_Color border = active
            ? (accent_green ? kColGreen : kColAccent)
            : (hovered ? kColAccent : kColBorder);
        Clay_Color fg = active ? kColText : (hovered ? kColText : kColMuted);

        const uint16_t pad_x = is_compact ? 7 : 9;
        CLAY(id, {
            .layout = {
                .sizing = { CLAY_SIZING_FIT(0), CLAY_SIZING_FIXED(btn_h) },
                .padding = { pad_x, pad_x, 0, 0 },
                .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER }
            },
            .backgroundColor = bg,
            .cornerRadius = CLAY_CORNER_RADIUS(4),
            .border = { .color = border, .width = { 1, 1, 1, 1, 0 } }
        }) {
            CLAY_TEXT(str(label), CLAY_TEXT_CONFIG({
                .textColor = fg,
                .fontSize = 13
            }));
        }
        return hovered && mouse_just_pressed && active_slider_ < 0;
    };

    auto emit_pill = [&](Clay_ElementId id, const char* label, bool active) -> bool {
        const Clay_ElementData data = Clay_GetElementData(id);
        const bool hovered = data.found && pt_in_box(mouse_x, mouse_y, data.boundingBox);
        Clay_Color bg = active ? kColAccentBg : (hovered ? kColCardHover : kColTrack);
        Clay_Color border = active ? kColAccent : kColBorder;
        Clay_Color fg = active ? kColText : kColMuted;

        CLAY(id, {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(pill_h) },
                .padding = { 4, 4, 0, 0 },
                .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER }
            },
            .backgroundColor = bg,
            .cornerRadius = CLAY_CORNER_RADIUS(4),
            .border = { .color = border, .width = { 1, 1, 1, 1, 0 } }
        }) {
            CLAY_TEXT(str(label), CLAY_TEXT_CONFIG({
                .textColor = fg,
                .fontSize = 12
            }));
        }
        return hovered && mouse_just_pressed && active_slider_ < 0;
    };

    auto emit_slider = [&](int sid, Clay_ElementId track_id, const char* label,
                           float& value, float min_v, float max_v,
                           const char* fmt, bool integer_snap) {
        const Clay_ElementData data = Clay_GetElementData(track_id);
        if (data.found) {
            const bool hovered = pt_in_box(mouse_x, mouse_y, data.boundingBox);
            if (hovered && mouse_just_pressed && active_slider_ < 0) {
                active_slider_ = sid;
            }
            if (active_slider_ == sid && mouse_down && data.boundingBox.width > 1.0f) {
                float t = std::clamp((mouse_x - data.boundingBox.x) / data.boundingBox.width, 0.0f, 1.0f);
                float next = min_v + t * (max_v - min_v);
                if (integer_snap) next = std::round(next);
                if (std::fabs(next - value) > 1e-4f) {
                    value = next;
                    state.mark_dirty();
                }
            }
        }

        const float frac = std::clamp((value - min_v) / std::max(1e-5f, max_v - min_v), 0.0f, 1.0f);
        char val_buf[32];
        std::snprintf(val_buf, sizeof(val_buf), fmt, value);

        CLAY_AUTO_ID({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                .childGap = 3,
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            }
        }) {
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                CLAY_TEXT(str(label), CLAY_TEXT_CONFIG({ .textColor = kColMuted, .fontSize = 12 }));
                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}
                CLAY_TEXT(str(val_buf), CLAY_TEXT_CONFIG({ .textColor = kColText, .fontSize = 12 }));
            }

            CLAY(track_id, {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(track_h) },
                    .padding = { 3, 3, 2, 2 },
                    .childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = kColTrack,
                .cornerRadius = CLAY_CORNER_RADIUS(4),
                .border = { .color = (active_slider_ == sid) ? kColAccent : kColBorder, .width = { 1, 1, 1, 1, 0 } }
            }) {
                CLAY_AUTO_ID({
                    .layout = {
                        .sizing = { CLAY_SIZING_PERCENT(std::max(0.03f, frac)), CLAY_SIZING_FIXED(fill_h) }
                    },
                    .backgroundColor = (active_slider_ == sid) ? kColAccentHi : kColAccent,
                    .cornerRadius = CLAY_CORNER_RADIUS(3)
                }) {}
            }
        }
    };

    auto emit_section_title = [&](const char* title) {
        CLAY_TEXT(str(title), CLAY_TEXT_CONFIG({
            .textColor = kColAccentHi,
            .fontSize = 12,
            .letterSpacing = 1
        }));
    };

    // Reusable control cards (shared identically between Desktop Sidebar and Mobile Tabbed Sheet)
    auto emit_source_card = [&]() {
        CLAY_AUTO_ID({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                .padding = { 8, 8, 7, 7 },
                .childGap = 6,
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            },
            .backgroundColor = kColCard,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .color = kColBorder, .width = { 1, 1, 1, 1, 0 } }
        }) {
            emit_section_title("SOURCE");
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .childGap = 4,
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                if (emit_pill(CLAY_ID("SrcImg"), "IMAGE", state.opts.source_mode == bitsmap::SourceMode::Image)) {
                    state.opts.source_mode = bitsmap::SourceMode::Image;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("SrcLin"), "LINEAR", state.opts.source_mode == bitsmap::SourceMode::LinearGradient)) {
                    state.opts.source_mode = bitsmap::SourceMode::LinearGradient;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("SrcRad"), "RADIAL", state.opts.source_mode == bitsmap::SourceMode::RadialGradient)) {
                    state.opts.source_mode = bitsmap::SourceMode::RadialGradient;
                    state.mark_dirty();
                }
            }
            if (state.opts.source_mode == bitsmap::SourceMode::LinearGradient) {
                emit_slider(SL_GRAD_ANGLE, CLAY_ID("SlGradAng"), "ANGLE",
                            state.opts.gradient.angle_deg, 0.0f, 360.0f, "%.0f deg", true);
            }
        }
    };

    auto emit_grid_card = [&]() {
        if (state.opts.source_mode != bitsmap::SourceMode::Image) return;
        CLAY_AUTO_ID({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                .padding = { 8, 8, 7, 7 },
                .childGap = 6,
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            },
            .backgroundColor = kColCard,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .color = kColBorder, .width = { 1, 1, 1, 1, 0 } }
        }) {
            emit_section_title("PIXEL GRID & SAMPLING");
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .childGap = 4,
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                if (emit_pill(CLAY_ID("SmpNear"), "NEAR", state.opts.sampling == bitsmap::SamplingMode::Nearest)) {
                    state.opts.sampling = bitsmap::SamplingMode::Nearest;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("SmpBox"), "BOX", state.opts.sampling == bitsmap::SamplingMode::BoxArea)) {
                    state.opts.sampling = bitsmap::SamplingMode::BoxArea;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("SmpClus"), "CLUS", state.opts.sampling == bitsmap::SamplingMode::ClusterMode)) {
                    state.opts.sampling = bitsmap::SamplingMode::ClusterMode;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("SmpSnap"), "SNAP", state.opts.sampling == bitsmap::SamplingMode::AutoGridSnap)) {
                    state.opts.sampling = bitsmap::SamplingMode::AutoGridSnap;
                    state.mark_dirty();
                }
            }

            if (state.opts.sampling == bitsmap::SamplingMode::AutoGridSnap) {
                float min_c = static_cast<float>(state.opts.grid_snap.min_cell_size);
                emit_slider(SL_MIN_CELL, CLAY_ID("SlMinCell"), "MIN CELL", min_c, 2.0f, 16.0f, "%.0f px", true);
                state.opts.grid_snap.min_cell_size = static_cast<int>(min_c);

                float max_c = static_cast<float>(state.opts.grid_snap.max_cell_size);
                emit_slider(SL_MAX_CELL, CLAY_ID("SlMaxCell"), "MAX CELL", max_c, 6.0f, 48.0f, "%.0f px", true);
                state.opts.grid_snap.max_cell_size = std::max(state.opts.grid_snap.min_cell_size, static_cast<int>(max_c));

                emit_slider(SL_SNAP_TOL, CLAY_ID("SlSnapTol"), "SNAP TOLERANCE",
                            state.opts.grid_snap.snap_tolerance, 0.10f, 0.60f, "%.2f", false);

                if (emit_pill(CLAY_ID("BtnTrimMix"),
                              state.opts.grid_snap.trim_border_mixels ? "TRIM BORDER MIXELS: ON" : "TRIM BORDER MIXELS: OFF",
                              state.opts.grid_snap.trim_border_mixels)) {
                    state.opts.grid_snap.trim_border_mixels = !state.opts.grid_snap.trim_border_mixels;
                    state.mark_dirty();
                }
            } else {
                float ps = static_cast<float>(state.opts.pixel_size);
                emit_slider(SL_PIXEL_SIZE, CLAY_ID("SlPixSize"), "PIXEL SIZE", ps, 1.0f, 24.0f, "%.0f px", true);
                state.opts.pixel_size = static_cast<int>(ps);

                emit_slider(SL_X_OFFSET, CLAY_ID("SlXOff"), "SUBPIXEL X OFFSET",
                            state.opts.x_offset, -0.5f, 0.5f, "%+.2f", false);
                emit_slider(SL_Y_OFFSET, CLAY_ID("SlYOff"), "SUBPIXEL Y OFFSET",
                            state.opts.y_offset, -0.5f, 0.5f, "%+.2f", false);
                emit_slider(SL_DARK_PRESERVE, CLAY_ID("SlDarkPres"), "DARK PRESERVE",
                            state.opts.dark_preserve, 0.0f, 1.0f, "%.2f", false);
            }
        }
    };

    auto emit_palette_card = [&]() {
        CLAY_AUTO_ID({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                .padding = { 8, 8, 7, 7 },
                .childGap = 6,
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            },
            .backgroundColor = kColCard,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .color = kColBorder, .width = { 1, 1, 1, 1, 0 } }
        }) {
            emit_section_title("PALETTE");
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .childGap = 4,
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                if (emit_pill(CLAY_ID("PalOk"), "OKLAB", state.opts.palette_mode == bitsmap::PaletteMode::AutoOklab)) {
                    state.opts.palette_mode = bitsmap::PaletteMode::AutoOklab;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("PalMc"), "MEDIAN", state.opts.palette_mode == bitsmap::PaletteMode::AutoMedianCut)) {
                    state.opts.palette_mode = bitsmap::PaletteMode::AutoMedianCut;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("PalBi"), "RETRO", state.opts.palette_mode == bitsmap::PaletteMode::Builtin)) {
                    state.opts.palette_mode = bitsmap::PaletteMode::Builtin;
                    state.mark_dirty();
                }
                if (!state.opts.custom_palette.empty()) {
                    if (emit_pill(CLAY_ID("PalCu"), "CUSTOM", state.opts.palette_mode == bitsmap::PaletteMode::Custom)) {
                        state.opts.palette_mode = bitsmap::PaletteMode::Custom;
                        state.mark_dirty();
                    }
                }
            }

            if (state.opts.palette_mode == bitsmap::PaletteMode::AutoOklab ||
                state.opts.palette_mode == bitsmap::PaletteMode::AutoMedianCut) {
                float mc = static_cast<float>(state.opts.max_colors);
                emit_slider(SL_MAX_COLORS, CLAY_ID("SlMaxCol"), "MAX COLORS", mc, 2.0f, 64.0f, "%.0f", true);
                state.opts.max_colors = static_cast<int>(mc);
            } else if (state.opts.palette_mode == bitsmap::PaletteMode::Builtin) {
                CLAY_AUTO_ID({
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                        .childGap = 4,
                        .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                        .layoutDirection = CLAY_LEFT_TO_RIGHT
                    }
                }) {
                    if (emit_button(CLAY_ID("PalPrev"), "<", false)) {
                        int idx = (static_cast<int>(state.opts.builtin_palette) + kBuiltinPaletteCount - 1) % kBuiltinPaletteCount;
                        state.opts.builtin_palette = static_cast<bitsmap::BuiltinPalette>(idx);
                        state.mark_dirty();
                    }
                    CLAY_AUTO_ID({
                        .layout = {
                            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(pill_h) },
                            .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER }
                        },
                        .backgroundColor = kColTrack,
                        .cornerRadius = CLAY_CORNER_RADIUS(4)
                    }) {
                        CLAY_TEXT(str(bitsmap::builtin_palette_name(state.opts.builtin_palette)),
                                  CLAY_TEXT_CONFIG({ .textColor = kColText, .fontSize = 12 }));
                    }
                    if (emit_button(CLAY_ID("PalNext"), ">", false)) {
                        int idx = (static_cast<int>(state.opts.builtin_palette) + 1) % kBuiltinPaletteCount;
                        state.opts.builtin_palette = static_cast<bitsmap::BuiltinPalette>(idx);
                        state.mark_dirty();
                    }
                }
            }

            // Live Palette Swatch Strip (up to 32 swatches in rows of 8)
            const size_t n_swatches = std::min<size_t>(state.result.palette.size(), 32);
            if (n_swatches > 0) {
                const float sw_h = is_compact ? 18.0f : 14.0f;
                for (size_t row = 0; row < n_swatches; row += 8) {
                    CLAY_AUTO_ID({
                        .layout = {
                            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(sw_h + 2.0f) },
                            .childGap = 3,
                            .layoutDirection = CLAY_LEFT_TO_RIGHT
                        }
                    }) {
                        for (size_t i = row; i < std::min(row + 8, n_swatches); ++i) {
                            const auto& c = state.result.palette[i];
                            CLAY_AUTO_ID({
                                .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(sw_h) } },
                                .backgroundColor = {
                                    static_cast<float>(c.r),
                                    static_cast<float>(c.g),
                                    static_cast<float>(c.b),
                                    255.0f
                                },
                                .cornerRadius = CLAY_CORNER_RADIUS(2),
                                .border = { .color = { 12, 14, 18, 255 }, .width = { 1, 1, 1, 1, 0 } }
                            }) {}
                        }
                    }
                }
            }
        }
    };

    auto emit_dither_card = [&]() {
        CLAY_AUTO_ID({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                .padding = { 8, 8, 7, 7 },
                .childGap = 6,
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            },
            .backgroundColor = kColCard,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .color = kColBorder, .width = { 1, 1, 1, 1, 0 } }
        }) {
            emit_section_title("DITHERING");
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .childGap = 4,
                    .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER },
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                if (emit_button(CLAY_ID("DithPrev"), "<", false)) {
                    int idx = (static_cast<int>(state.opts.dither) + kDitherModeCount - 1) % kDitherModeCount;
                    state.opts.dither = static_cast<bitsmap::DitherMode>(idx);
                    state.mark_dirty();
                }
                CLAY_AUTO_ID({
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(pill_h) },
                        .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = kColTrack,
                    .cornerRadius = CLAY_CORNER_RADIUS(4)
                }) {
                    CLAY_TEXT(str(dither_mode_name(state.opts.dither)),
                              CLAY_TEXT_CONFIG({ .textColor = kColText, .fontSize = 12 }));
                }
                if (emit_button(CLAY_ID("DithNext"), ">", false)) {
                    int idx = (static_cast<int>(state.opts.dither) + 1) % kDitherModeCount;
                    state.opts.dither = static_cast<bitsmap::DitherMode>(idx);
                    state.mark_dirty();
                }
            }

            emit_slider(SL_DITHER_STR, CLAY_ID("SlDithStr"), "STRENGTH",
                        state.opts.dither_strength, 0.0f, 1.5f, "%.2f", false);

            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .childGap = 4,
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                if (emit_pill(CLAY_ID("MetOk"), "OKLAB", state.opts.metric == bitsmap::ColorMetric::Oklab)) {
                    state.opts.metric = bitsmap::ColorMetric::Oklab;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("MetRm"), "REDMEAN", state.opts.metric == bitsmap::ColorMetric::Redmean)) {
                    state.opts.metric = bitsmap::ColorMetric::Redmean;
                    state.mark_dirty();
                }
                if (emit_pill(CLAY_ID("MetRgb"), "RGB", state.opts.metric == bitsmap::ColorMetric::RGB)) {
                    state.opts.metric = bitsmap::ColorMetric::RGB;
                    state.mark_dirty();
                }
            }
        }
    };

    auto emit_fx_card = [&]() {
        CLAY_AUTO_ID({
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                .padding = { 8, 8, 7, 7 },
                .childGap = 5,
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            },
            .backgroundColor = kColCard,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .color = kColBorder, .width = { 1, 1, 1, 1, 0 } }
        }) {
            emit_section_title("ADJUST & EXPORT");
            emit_slider(SL_CONTRAST, CLAY_ID("SlCont"), "CONTRAST",
                        state.opts.adjust.contrast, 0.25f, 2.25f, "%.2f", false);
            emit_slider(SL_SATURATION, CLAY_ID("SlSat"), "SATURATION",
                        state.opts.adjust.saturation, 0.0f, 2.25f, "%.2f", false);
            emit_slider(SL_SHARPEN, CLAY_ID("SlSharp"), "SHARPEN",
                        state.opts.adjust.sharpen, 0.0f, 2.0f, "%.2f", false);
            emit_slider(SL_EDGE_DARKEN, CLAY_ID("SlEdgeDark"), "DARK EDGES",
                        state.opts.adjust.edge_darken, 0.0f, 2.0f, "%.2f", false);

            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .childGap = 4,
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                if (emit_pill(CLAY_ID("BtnOutl"),
                              state.opts.add_outline ? "OUTLINE: ON" : "OUTLINE: OFF",
                              state.opts.add_outline)) {
                    state.opts.add_outline = !state.opts.add_outline;
                    state.mark_dirty();
                }
            }

            if (state.opts.add_outline) {
                CLAY_AUTO_ID({
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                        .childGap = 4,
                        .layoutDirection = CLAY_LEFT_TO_RIGHT
                    }
                }) {
                    if (emit_pill(CLAY_ID("OutAlpha"), "ALPHA",
                                  state.opts.outline_mode == bitsmap::OutlineMode::Alpha)) {
                        state.opts.outline_mode = bitsmap::OutlineMode::Alpha;
                        state.mark_dirty();
                    }
                    if (emit_pill(CLAY_ID("OutEdge"), "EDGE",
                                  state.opts.outline_mode == bitsmap::OutlineMode::Edge)) {
                        state.opts.outline_mode = bitsmap::OutlineMode::Edge;
                        state.mark_dirty();
                    }
                    if (emit_pill(CLAY_ID("OutSel"), "SEL-OUT",
                                  state.opts.outline_mode == bitsmap::OutlineMode::SelOut)) {
                        state.opts.outline_mode = bitsmap::OutlineMode::SelOut;
                        state.mark_dirty();
                    }
                }
                if (state.opts.outline_mode != bitsmap::OutlineMode::Alpha) {
                    emit_slider(SL_OUTLINE_THRESH, CLAY_ID("SlOutThr"), "EDGE THRESH",
                                state.opts.outline_threshold, 0.05f, 0.60f, "%.2f", false);
                }
            }

            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) },
                    .childGap = 4,
                    .childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER },
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                CLAY_TEXT(str("SCALE"), CLAY_TEXT_CONFIG({ .textColor = kColMuted, .fontSize = 12 }));
                if (emit_pill(CLAY_ID("Sc1"), "1x", state.opts.export_scale == 1)) state.opts.export_scale = 1;
                if (emit_pill(CLAY_ID("Sc2"), "2x", state.opts.export_scale == 2)) state.opts.export_scale = 2;
                if (emit_pill(CLAY_ID("Sc4"), "4x", state.opts.export_scale == 4)) state.opts.export_scale = 4;
                if (emit_pill(CLAY_ID("Sc8"), "8x", state.opts.export_scale == 8)) state.opts.export_scale = 8;
            }
        }
    };

    Clay_BeginLayout();

    // Root vertical container
    CLAY(CLAY_ID("Root"), {
        .layout = {
            .sizing = { CLAY_SIZING_FIXED(fb_w), CLAY_SIZING_FIXED(fb_h) },
            .layoutDirection = CLAY_TOP_TO_BOTTOM
        },
        .backgroundColor = kColBg
    }) {
        // ==================== TOP BAR ====================
        CLAY(CLAY_ID("TopBar"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(is_compact ? 46.0f : 44.0f) },
                .padding = { is_compact ? uint16_t(8) : uint16_t(12), is_compact ? uint16_t(8) : uint16_t(12), 0, 0 },
                .childGap = is_compact ? uint16_t(5) : uint16_t(8),
                .childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER },
                .layoutDirection = CLAY_LEFT_TO_RIGHT
            },
            .backgroundColor = kColTopbar,
            .border = { .color = kColBorder, .width = { 0, 0, 0, 1, 0 } }
        }) {
            CLAY_TEXT(str(is_compact ? "BITS" : "BITSMAP"), CLAY_TEXT_CONFIG({
                .textColor = kColText,
                .fontSize = 16,
                .letterSpacing = 1
            }));

            if (!is_compact) {
                CLAY_TEXT(str("v0.1"), CLAY_TEXT_CONFIG({
                    .textColor = kColAccent,
                    .fontSize = 12
                }));
                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(8), CLAY_SIZING_FIXED(1) } } }) {}

                if (emit_button(CLAY_ID("PreRetro"), "1 RETRO", state.active_preset == bitsmap::ProcessPreset::RetroPixel)) {
                    state.apply_preset(bitsmap::ProcessPreset::RetroPixel);
                    state.show_toast("PRESET: RETRO PIXEL");
                }
                if (emit_button(CLAY_ID("PreSnap"), "2 AI GRID SNAP", state.active_preset == bitsmap::ProcessPreset::AiGridSnap)) {
                    state.apply_preset(bitsmap::ProcessPreset::AiGridSnap);
                    state.show_toast("PRESET: AI GRID SNAP");
                }
                if (emit_button(CLAY_ID("PreGB"), "3 GAME BOY", state.active_preset == bitsmap::ProcessPreset::GameBoy)) {
                    state.apply_preset(bitsmap::ProcessPreset::GameBoy);
                    state.show_toast("PRESET: GAME BOY");
                }
                if (emit_button(CLAY_ID("PreMac"), "4 1-BIT MAC", state.active_preset == bitsmap::ProcessPreset::OneBitMac)) {
                    state.apply_preset(bitsmap::ProcessPreset::OneBitMac);
                    state.show_toast("PRESET: 1-BIT MAC");
                }
                if (emit_button(CLAY_ID("PreGrad"), "5 GRADIENT", state.active_preset == bitsmap::ProcessPreset::DitherGradient)) {
                    state.apply_preset(bitsmap::ProcessPreset::DitherGradient);
                    state.show_toast("PRESET: DITHER GRADIENT");
                }

                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}

                if (emit_button(CLAY_ID("BtnOpen"), "OPEN", false)) {
                    actions_.push({ UIActionKind::OpenFile });
                }
                if (emit_button(CLAY_ID("BtnCopyPng"), "COPY PNG", false)) {
                    actions_.push({ UIActionKind::CopyPng });
                }
                if (emit_button(CLAY_ID("BtnSavePng"), "SAVE PNG", true, true)) {
                    actions_.push({ UIActionKind::SavePng });
                }
                if (emit_button(CLAY_ID("BtnSavePal"), "SAVE PAL", false)) {
                    actions_.push({ UIActionKind::SavePalette });
                }
            } else {
                // Compact preset cycler (< PRESET >)
                if (emit_button(CLAY_ID("PrePrev"), "<", false)) {
                    int idx = (static_cast<int>(state.active_preset) + kPresetCount - 1) % kPresetCount;
                    state.apply_preset(static_cast<bitsmap::ProcessPreset>(idx));
                    state.show_toast(std::string("PRESET: ") + preset_short_name(state.active_preset));
                }
                CLAY_AUTO_ID({
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(btn_h) },
                        .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = kColAccentBg,
                    .cornerRadius = CLAY_CORNER_RADIUS(4),
                    .border = { .color = kColAccent, .width = { 1, 1, 1, 1, 0 } }
                }) {
                    CLAY_TEXT(str(preset_short_name(state.active_preset)),
                              CLAY_TEXT_CONFIG({ .textColor = kColText, .fontSize = 12 }));
                }
                if (emit_button(CLAY_ID("PreNext"), ">", false)) {
                    int idx = (static_cast<int>(state.active_preset) + 1) % kPresetCount;
                    state.apply_preset(static_cast<bitsmap::ProcessPreset>(idx));
                    state.show_toast(std::string("PRESET: ") + preset_short_name(state.active_preset));
                }

                if (emit_button(CLAY_ID("BtnOpen"), "OPEN", false)) {
                    actions_.push({ UIActionKind::OpenFile });
                }
                if (emit_button(CLAY_ID("BtnSavePng"), "PNG", true, true)) {
                    actions_.push({ UIActionKind::SavePng });
                }
                if (emit_button(CLAY_ID("BtnSavePal"), "PAL", false)) {
                    actions_.push({ UIActionKind::SavePalette });
                }
            }
        }

        // ==================== MAIN WORKSPACE ====================
        CLAY(CLAY_ID("MainArea"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                .layoutDirection = is_compact ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT
            }
        }) {
            if (!is_compact) {
                // ---------- DESKTOP: SCROLLABLE LEFT SIDEBAR ----------
                CLAY(CLAY_ID("Sidebar"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIXED(304), CLAY_SIZING_GROW(0) },
                        .padding = { 10, 10, 10, 10 },
                        .childGap = 8,
                        .layoutDirection = CLAY_TOP_TO_BOTTOM
                    },
                    .backgroundColor = kColPanel,
                    .clip = { .vertical = true, .childOffset = Clay_GetScrollOffset() },
                    .border = { .color = kColBorder, .width = { 0, 1, 0, 0, 0 } }
                }) {
                    emit_source_card();
                    emit_grid_card();
                    emit_palette_card();
                    emit_dither_card();
                    emit_fx_card();
                }

                // ---------- DESKTOP: SPLIT-WIPE VIEWPORT ----------
                CLAY(CLAY_ID("CanvasViewport"), {
                    .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } },
                    .custom = { .customData = reinterpret_cast<void*>(static_cast<intptr_t>(kCanvasCustomTag)) }
                }) {}
            } else {
                // ---------- MOBILE: FULL-WIDTH VIEWPORT ON TOP ----------
                CLAY(CLAY_ID("CanvasViewport"), {
                    .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) } },
                    .custom = { .customData = reinterpret_cast<void*>(static_cast<intptr_t>(kCanvasCustomTag)) }
                }) {}

                // ---------- MOBILE: TAB BAR ----------
                CLAY(CLAY_ID("MobileTabBar"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(38) },
                        .padding = { 6, 6, 4, 4 },
                        .childGap = 4,
                        .childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER },
                        .layoutDirection = CLAY_LEFT_TO_RIGHT
                    },
                    .backgroundColor = kColTopbar,
                    .border = { .color = kColBorder, .width = { 0, 0, 1, 1, 0 } }
                }) {
                    if (emit_pill(CLAY_ID("TabGrid"), "GRID",
                                  !state.mobile_sheet_collapsed && state.mobile_tab == MobileTab::Grid)) {
                        state.mobile_tab = MobileTab::Grid;
                        state.mobile_sheet_collapsed = false;
                    }
                    if (emit_pill(CLAY_ID("TabPal"), "PAL",
                                  !state.mobile_sheet_collapsed && state.mobile_tab == MobileTab::Palette)) {
                        state.mobile_tab = MobileTab::Palette;
                        state.mobile_sheet_collapsed = false;
                    }
                    if (emit_pill(CLAY_ID("TabDith"), "DITHER",
                                  !state.mobile_sheet_collapsed && state.mobile_tab == MobileTab::Dither)) {
                        state.mobile_tab = MobileTab::Dither;
                        state.mobile_sheet_collapsed = false;
                    }
                    if (emit_pill(CLAY_ID("TabFx"), "FX",
                                  !state.mobile_sheet_collapsed && state.mobile_tab == MobileTab::Fx)) {
                        state.mobile_tab = MobileTab::Fx;
                        state.mobile_sheet_collapsed = false;
                    }
                    if (emit_button(CLAY_ID("TabToggle"), state.mobile_sheet_collapsed ? "^" : "v", false)) {
                        state.mobile_sheet_collapsed = !state.mobile_sheet_collapsed;
                    }
                }

                // ---------- MOBILE: COLLAPSIBLE SCROLLABLE BOTTOM SHEET ----------
                if (!state.mobile_sheet_collapsed) {
                    CLAY(CLAY_ID("BottomSheet"), {
                        .layout = {
                            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_PERCENT(0.42f) },
                            .padding = { 8, 8, 8, 8 },
                            .childGap = 8,
                            .layoutDirection = CLAY_TOP_TO_BOTTOM
                        },
                        .backgroundColor = kColPanel,
                        .clip = { .vertical = true, .childOffset = Clay_GetScrollOffset() }
                    }) {
                        switch (state.mobile_tab) {
                            case MobileTab::Grid:
                                emit_source_card();
                                emit_grid_card();
                                break;
                            case MobileTab::Palette:
                                emit_palette_card();
                                break;
                            case MobileTab::Dither:
                                emit_dither_card();
                                break;
                            case MobileTab::Fx:
                                emit_fx_card();
                                break;
                        }
                    }
                }
            }
        }

        // ==================== BOTTOM STATUS BAR ====================
        CLAY(CLAY_ID("StatusBar"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(is_compact ? 36.0f : 28.0f) },
                .padding = { is_compact ? uint16_t(8) : uint16_t(12), is_compact ? uint16_t(8) : uint16_t(12), 0, 0 },
                .childGap = is_compact ? uint16_t(6) : uint16_t(10),
                .childAlignment = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER },
                .layoutDirection = CLAY_LEFT_TO_RIGHT
            },
            .backgroundColor = kColTopbar,
            .border = { .color = kColBorder, .width = { 0, 0, 1, 0, 0 } }
        }) {
            char status_buf[192];
            if (is_compact) {
                std::snprintf(status_buf, sizeof(status_buf),
                              "%dx%d | %zuc | %.1fms",
                              state.result.grid_w, state.result.grid_h,
                              state.result.palette.size(),
                              state.last_process_ms);
            } else {
                std::snprintf(status_buf, sizeof(status_buf),
                              "%s  |  GRID %dx%d (cell %.1fx%.1f)  |  %zu COLORS  |  %.1f ms  |  ZOOM %.0f%%",
                              state.image_name.c_str(),
                              state.result.grid_w, state.result.grid_h,
                              state.result.detected_cell_x, state.result.detected_cell_y,
                              state.result.palette.size(),
                              state.last_process_ms,
                              state.zoom * 100.0f);
            }
            CLAY_TEXT(str(status_buf), CLAY_TEXT_CONFIG({
                .textColor = kColMuted,
                .fontSize = 12
            }));

            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}

            if (emit_button(CLAY_ID("BtnViewMode"),
                            is_compact
                                ? (state.view_mode == ViewMode::SplitWipe ? "SPLIT" :
                                   (state.view_mode == ViewMode::PixelOnly ? "PIXEL" : "ORIG"))
                                : (state.view_mode == ViewMode::SplitWipe ? "VIEW: SPLIT" :
                                   (state.view_mode == ViewMode::PixelOnly ? "VIEW: PIXEL" : "VIEW: ORIG")),
                            state.view_mode == ViewMode::SplitWipe)) {
                state.view_mode = static_cast<ViewMode>((static_cast<int>(state.view_mode) + 1) % 3);
            }
            if (emit_button(CLAY_ID("BtnGrid"), is_compact ? "GRID" : "GRID [G]", state.show_grid)) {
                state.show_grid = !state.show_grid;
            }
            if (emit_button(CLAY_ID("BtnReset"), is_compact ? "1:1" : "RESET [R]", false)) {
                state.reset_view();
            }
        }
    }

    Clay_RenderCommandArray cmds = Clay_EndLayout(dt);

    // ==================== OPENGL RENDER PASS ====================
    glViewport(0, 0, static_cast<GLsizei>(fb_w), static_cast<GLsizei>(fb_h));
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(fb_w), static_cast<double>(fb_h), 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    g_solid_batch.clear();
    g_text_batch.clear();

    auto flush_all = [&]() {
        g_solid_batch.flush(0);
        g_text_batch.flush(font_tex_);
    };

    for (int32_t i = 0; i < cmds.length; ++i) {
        const Clay_RenderCommand* cmd = Clay_RenderCommandArray_Get(&cmds, i);
        const Clay_BoundingBox bb = cmd->boundingBox;

        switch (cmd->commandType) {
            case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
                const auto& r = cmd->renderData.rectangle;
                g_solid_batch.push_rounded_rect(bb.x, bb.y, bb.width, bb.height,
                                                r.cornerRadius.topLeft, r.backgroundColor);
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_BORDER: {
                const auto& b = cmd->renderData.border;
                if (b.width.left > 0)   g_solid_batch.push_quad(bb.x, bb.y, static_cast<float>(b.width.left), bb.height, b.color);
                if (b.width.right > 0)  g_solid_batch.push_quad(bb.x + bb.width - b.width.right, bb.y, static_cast<float>(b.width.right), bb.height, b.color);
                if (b.width.top > 0)    g_solid_batch.push_quad(bb.x, bb.y, bb.width, static_cast<float>(b.width.top), b.color);
                if (b.width.bottom > 0) g_solid_batch.push_quad(bb.x, bb.y + bb.height - b.width.bottom, bb.width, static_cast<float>(b.width.bottom), b.color);
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_TEXT: {
                const auto& t = cmd->renderData.text;
                g_text_batch.push_text_atlas(t.stringContents.chars, t.stringContents.length,
                                             bb.x, bb.y, static_cast<float>(t.fontSize),
                                             static_cast<float>(t.letterSpacing), t.textColor);
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
                const auto tag = static_cast<int>(reinterpret_cast<intptr_t>(cmd->renderData.custom.customData));
                if (tag == kCanvasCustomTag) {
                    flush_all();
                    canvas_x_ = bb.x;
                    canvas_y_ = bb.y;
                    canvas_w_ = bb.width;
                    canvas_h_ = bb.height;
                    render_canvas_viewport(state, bb.x, bb.y, bb.width, bb.height, fb_h);
                }
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
                flush_all();
                glEnable(GL_SCISSOR_TEST);
                glScissor(static_cast<GLint>(bb.x),
                          static_cast<GLint>(fb_h - (bb.y + bb.height)),
                          static_cast<GLsizei>(bb.width),
                          static_cast<GLsizei>(bb.height));
                break;
            }
            case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END: {
                flush_all();
                glDisable(GL_SCISSOR_TEST);
                break;
            }
            default:
                break;
        }
    }

    flush_all();

    prev_mouse_down_ = mouse_down;
    prev_right_down_ = right_down;
    prev_mouse_x_ = mouse_x;
    prev_mouse_y_ = mouse_y;
}

} // namespace bitsmap_app
