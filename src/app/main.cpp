#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "app_state.hpp"
#include "bitsmap_ui.hpp"
#include "png_writer.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#endif

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <GLES2/gl2.h>
#else
#if defined(_WIN32)
#include <GL/gl.h>
#elif defined(__APPLE__)
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif
#endif

namespace {

bitsmap_app::AppState g_state;
bitsmap_app::BitsmapUI g_ui;
GLFWwindow* g_window = nullptr;

double g_mouse_x = 0.0;
double g_mouse_y = 0.0;
bool g_left_down = false;
bool g_right_down = false;
float g_scroll_y = 0.0f;
double g_last_time = 0.0;

std::string to_lower_ext(const std::string& name) {
    std::string ext = std::filesystem::path(name).extension().string();
    for (char& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return ext;
}

std::string default_png_filename(const std::string& img_name) {
    std::filesystem::path p(img_name.empty() ? "bitsmap" : img_name);
    return p.stem().string() + "_pixel.png";
}

std::string default_pal_filename(const std::string& img_name) {
    std::filesystem::path p(img_name.empty() ? "bitsmap" : img_name);
    return p.stem().string() + "_palette.hex";
}

bool load_bytes(const uint8_t* bytes, int len, const std::string& name) {
    if (!bytes || len <= 0) return false;

    const std::string ext = to_lower_ext(name);
    if (ext == ".hex" || ext == ".gpl" || ext == ".pal") {
        std::string text(reinterpret_cast<const char*>(bytes), static_cast<size_t>(len));
        auto pal = bitsmap::parse_palette_auto(text);
        if (pal.empty()) {
            g_state.show_toast("FAILED TO PARSE PALETTE", 3.0);
            return false;
        }
        g_state.opts.custom_palette = std::move(pal);
        g_state.opts.palette_mode = bitsmap::PaletteMode::Custom;
        g_state.mark_dirty();
        g_state.show_toast("LOADED PALETTE (" + std::to_string(g_state.opts.custom_palette.size()) + " COLORS)", 2.6);
        return true;
    }

    int w = 0, h = 0, comp = 0;
    unsigned char* pixels = stbi_load_from_memory(bytes, len, &w, &h, &comp, 4);
    if (!pixels) {
        g_state.show_toast("FAILED TO DECODE IMAGE", 3.5);
        return false;
    }
    g_state.rgba.assign(pixels, pixels + static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    stbi_image_free(pixels);
    g_state.image_w = w;
    g_state.image_h = h;
    g_state.image_name = name.empty() ? "dropped_image.png" : name;
    g_state.opts.source_mode = bitsmap::SourceMode::Image;
    g_state.src_texture_dirty = true;
    g_state.mark_dirty();
    g_state.reset_view();
    g_state.show_toast("LOADED " + g_state.image_name, 2.2);
    return true;
}

#if !defined(__EMSCRIPTEN__)
bool load_file_from_disk(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        g_state.show_toast("COULD NOT OPEN FILE", 3.0);
        return false;
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) return false;
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    if (!ifs.read(reinterpret_cast<char*>(buf.data()), sz)) return false;
    return load_bytes(buf.data(), static_cast<int>(buf.size()), path.filename().string());
}
#endif

void handle_open_file() {
#if defined(__EMSCRIPTEN__)
    EM_ASM({
        if (window.bitsmapTriggerFileOpen) window.bitsmapTriggerFileOpen();
    });
#elif defined(_WIN32)
    wchar_t file_buf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter =
        L"Images & Palettes (*.png;*.jpg;*.bmp;*.gif;*.hex;*.gpl;*.pal)\0*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.gif;*.hex;*.gpl;*.pal\0"
        L"All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        load_file_from_disk(std::filesystem::path(file_buf));
    }
#else
    g_state.show_toast("DRAG & DROP AN IMAGE OR PALETTE ONTO THE WINDOW", 3.0);
#endif
}

void handle_save_png() {
    // Re-run at native 1x for indexed/header or user's export_scale for RGBA
    bitsmap::ProcessOptions native_opts = g_state.opts;
    native_opts.export_scale = 1;

    bitsmap::ProcessResult exp;
    if (g_state.opts.source_mode == bitsmap::SourceMode::Image) {
        if (g_state.rgba.empty()) {
            g_state.show_toast("NO IMAGE TO EXPORT", 2.5);
            return;
        }
        exp = bitsmap::process_rgba(g_state.rgba.data(), g_state.image_w, g_state.image_h, native_opts);
    } else {
        exp = bitsmap::generate_gradient(native_opts);
    }

    if (!exp.ok || exp.output.empty()) {
        g_state.show_toast("EXPORT FAILED", 2.5);
        return;
    }

    const int scale = std::clamp(g_state.opts.export_scale, 1, 32);
    const std::string suggested = default_png_filename(g_state.image_name);

#if defined(__EMSCRIPTEN__)
    std::vector<uint8_t> png = bitsmap_app::encode_png_indexed(
        exp.indexed.data(), exp.output.pixels.data(),
        exp.grid_w, exp.grid_h, exp.palette, scale
    );
    EM_ASM({
        const ptr = $0;
        const len = $1;
        const name = UTF8ToString($2);
        const bytes = new Uint8Array(Module.HEAPU8.buffer, ptr, len).slice();
        const blob = new Blob([bytes], { type: "image/png" });
        const url = URL.createObjectURL(blob);
        const a = document.createElement("a");
        a.href = url;
        a.download = name;
        document.body.appendChild(a);
        a.click();
        a.remove();
        URL.revokeObjectURL(url);
    }, png.data(), static_cast<int>(png.size()), suggested.c_str());
    g_state.show_toast("DOWNLOADED " + suggested, 2.4);
#elif defined(_WIN32)
    wchar_t file_buf[MAX_PATH] = {};
    const std::wstring wname(suggested.begin(), suggested.end());
    wcsncpy_s(file_buf, wname.c_str(), MAX_PATH - 1);

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter =
        L"Indexed PNG — PLTE (*.png)\0*.png\0"
        L"RGBA PNG (*.png)\0*.png\0"
        L"C/C++ Header Byte Array (*.h)\0*.h\0"
        L"All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"png";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) {
        std::filesystem::path out_path(file_buf);
        const std::string ext = to_lower_ext(out_path.filename().string());
        if (ext == ".h" || ext == ".hpp" || ofn.nFilterIndex == 3) {
            std::string hdr = bitsmap::export_c_header(exp, out_path.stem().string());
            std::ofstream ofs(out_path, std::ios::binary);
            if (ofs) {
                ofs.write(hdr.data(), static_cast<std::streamsize>(hdr.size()));
                g_state.show_toast("SAVED HEADER " + out_path.filename().string(), 2.8);
            } else {
                g_state.show_toast("ERROR WRITING HEADER FILE", 3.0);
            }
        } else if (ofn.nFilterIndex == 2) {
            bitsmap::ProcessResult rgba_res = (g_state.opts.source_mode == bitsmap::SourceMode::Image)
                ? bitsmap::process_rgba(g_state.rgba.data(), g_state.image_w, g_state.image_h, g_state.opts)
                : bitsmap::generate_gradient(g_state.opts);
            std::vector<uint8_t> png = bitsmap_app::encode_png_rgba(
                rgba_res.output.pixels.data(), rgba_res.output.width, rgba_res.output.height
            );
            std::ofstream ofs(out_path, std::ios::binary);
            if (ofs) {
                ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
                g_state.show_toast("SAVED RGBA " + out_path.filename().string() +
                                   " (" + std::to_string(rgba_res.output.width) + "x" + std::to_string(rgba_res.output.height) + ")", 2.8);
            } else {
                g_state.show_toast("ERROR WRITING PNG FILE", 3.0);
            }
        } else {
            std::vector<uint8_t> png = bitsmap_app::encode_png_indexed(
                exp.indexed.data(), exp.output.pixels.data(),
                exp.grid_w, exp.grid_h, exp.palette, scale
            );
            std::ofstream ofs(out_path, std::ios::binary);
            if (ofs) {
                ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
                g_state.show_toast("SAVED INDEXED " + out_path.filename().string() +
                                   " (" + std::to_string(exp.grid_w * scale) + "x" + std::to_string(exp.grid_h * scale) + ")", 2.8);
            } else {
                g_state.show_toast("ERROR WRITING PNG FILE", 3.0);
            }
        }
    }
#else
    std::vector<uint8_t> png = bitsmap_app::encode_png_indexed(
        exp.indexed.data(), exp.output.pixels.data(),
        exp.grid_w, exp.grid_h, exp.palette, scale
    );
    std::ofstream ofs(suggested, std::ios::binary);
    if (ofs) {
        ofs.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
        g_state.show_toast("SAVED " + suggested, 2.6);
    }
#endif
}

void handle_copy_png() {
    bitsmap::ProcessResult exp;
    if (g_state.opts.source_mode == bitsmap::SourceMode::Image) {
        if (g_state.rgba.empty()) {
            g_state.show_toast("NO IMAGE TO COPY", 2.2);
            return;
        }
        exp = bitsmap::process_rgba(g_state.rgba.data(), g_state.image_w, g_state.image_h, g_state.opts);
    } else {
        exp = bitsmap::generate_gradient(g_state.opts);
    }
    if (!exp.ok || exp.output.empty()) {
        g_state.show_toast("COPY FAILED", 2.2);
        return;
    }

    std::vector<uint8_t> png = bitsmap_app::encode_png_rgba(
        exp.output.pixels.data(), exp.output.width, exp.output.height
    );

#if defined(__EMSCRIPTEN__)
    EM_ASM({
        const ptr = $0;
        const len = $1;
        const bytes = new Uint8Array(Module.HEAPU8.buffer, ptr, len).slice();
        if (navigator.clipboard && window.ClipboardItem) {
            const blob = new Blob([bytes], { type: "image/png" });
            navigator.clipboard.write([new ClipboardItem({ "image/png": blob })]).catch(function(){});
        }
    }, png.data(), static_cast<int>(png.size()));
    g_state.show_toast("COPIED PNG TO CLIPBOARD", 2.2);
#elif defined(_WIN32)
    if (!OpenClipboard(nullptr)) {
        g_state.show_toast("COULD NOT OPEN CLIPBOARD", 2.4);
        return;
    }
    EmptyClipboard();

    // 1. Register & set PNG format (preserves exact alpha in Aseprite, Discord, browsers, Figma)
    UINT png_fmt = RegisterClipboardFormatA("PNG");
    if (png_fmt != 0 && !png.empty()) {
        HGLOBAL hPng = GlobalAlloc(GMEM_MOVEABLE, png.size());
        if (hPng) {
            void* dst = GlobalLock(hPng);
            if (dst) {
                std::memcpy(dst, png.data(), png.size());
                GlobalUnlock(hPng);
                SetClipboardData(png_fmt, hPng);
            } else {
                GlobalFree(hPng);
            }
        }
    }

    // 2. Also set CF_DIB (32-bit BGRA top-down) for universal Windows app compatibility
    const int w = exp.output.width;
    const int h = exp.output.height;
    const size_t px_bytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
    HGLOBAL hDib = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + px_bytes);
    if (hDib) {
        uint8_t* dst = static_cast<uint8_t*>(GlobalLock(hDib));
        if (dst) {
            BITMAPINFOHEADER bih{};
            bih.biSize = sizeof(BITMAPINFOHEADER);
            bih.biWidth = w;
            bih.biHeight = -h; // top-down DIB
            bih.biPlanes = 1;
            bih.biBitCount = 32;
            bih.biCompression = BI_RGB;
            bih.biSizeImage = static_cast<DWORD>(px_bytes);
            std::memcpy(dst, &bih, sizeof(bih));
            uint8_t* out_px = dst + sizeof(bih);
            const uint8_t* src_px = exp.output.pixels.data();
            for (size_t i = 0; i < px_bytes; i += 4) {
                out_px[i + 0] = src_px[i + 2]; // B
                out_px[i + 1] = src_px[i + 1]; // G
                out_px[i + 2] = src_px[i + 0]; // R
                out_px[i + 3] = src_px[i + 3]; // A
            }
            GlobalUnlock(hDib);
            SetClipboardData(CF_DIB, hDib);
        } else {
            GlobalFree(hDib);
        }
    }

    CloseClipboard();
    g_state.show_toast("COPIED PNG (" + std::to_string(w) + "x" + std::to_string(h) + ")", 2.4);
#else
    g_state.show_toast("CLIPBOARD COPY AVAILABLE ON WINDOWS / WEB", 2.4);
#endif
}

void handle_save_palette() {
    if (g_state.result.palette.empty()) {
        g_state.show_toast("NO PALETTE TO EXPORT", 2.5);
        return;
    }
    const std::string suggested = default_pal_filename(g_state.image_name);
#if defined(__EMSCRIPTEN__)
    const std::string hex = bitsmap::export_palette_hex(g_state.result.palette);
    EM_ASM({
        const txt = UTF8ToString($0);
        const name = UTF8ToString($1);
        const blob = new Blob([txt], { type: "text/plain;charset=utf-8" });
        const url = URL.createObjectURL(blob);
        const a = document.createElement("a");
        a.href = url;
        a.download = name;
        document.body.appendChild(a);
        a.click();
        a.remove();
        URL.revokeObjectURL(url);
    }, hex.c_str(), suggested.c_str());
    g_state.show_toast("DOWNLOADED " + suggested, 2.4);
#elif defined(_WIN32)
    wchar_t file_buf[MAX_PATH] = {};
    const std::wstring wname(suggested.begin(), suggested.end());
    wcsncpy_s(file_buf, wname.c_str(), MAX_PATH - 1);

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = L"Lospec Hex (*.hex)\0*.hex\0GIMP Palette (*.gpl)\0*.gpl\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"hex";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) {
        std::filesystem::path out_path(file_buf);
        const std::string ext = to_lower_ext(out_path.filename().string());
        const std::string content = (ext == ".gpl")
            ? bitsmap::export_palette_gpl(g_state.result.palette, out_path.stem().string())
            : bitsmap::export_palette_hex(g_state.result.palette);
        std::ofstream ofs(out_path, std::ios::binary);
        if (ofs) {
            ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
            g_state.show_toast("SAVED " + out_path.filename().string(), 2.6);
        } else {
            g_state.show_toast("ERROR WRITING PALETTE", 3.0);
        }
    }
#else
    const std::string hex = bitsmap::export_palette_hex(g_state.result.palette);
    std::ofstream ofs(suggested, std::ios::binary);
    if (ofs) {
        ofs.write(hex.data(), static_cast<std::streamsize>(hex.size()));
        g_state.show_toast("SAVED " + suggested, 2.6);
    }
#endif
}

void cursor_pos_cb(GLFWwindow* /*w*/, double x, double y) {
    g_mouse_x = x;
    g_mouse_y = y;
}

void mouse_btn_cb(GLFWwindow* /*w*/, int button, int action, int /*mods*/) {
    if (button == GLFW_MOUSE_BUTTON_LEFT)  g_left_down = (action == GLFW_PRESS);
    if (button == GLFW_MOUSE_BUTTON_RIGHT) g_right_down = (action == GLFW_PRESS);
}

void scroll_cb(GLFWwindow* /*w*/, double /*xoff*/, double yoff) {
    g_scroll_y += static_cast<float>(yoff);
}

#if !defined(__EMSCRIPTEN__)
void drop_cb(GLFWwindow* /*w*/, int count, const char** paths) {
    for (int i = 0; i < count; ++i) {
        if (paths && paths[i]) {
            load_file_from_disk(std::filesystem::path(paths[i]));
        }
    }
}
#endif

void key_cb(GLFWwindow* /*w*/, int key, int /*scancode*/, int action, int mods) {
    if (action != GLFW_PRESS) return;
    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
    if (ctrl && key == GLFW_KEY_O) { handle_open_file(); return; }
    if (ctrl && key == GLFW_KEY_S) { handle_save_png();  return; }
    if (ctrl && key == GLFW_KEY_C) { handle_copy_png();  return; }

    if (key == GLFW_KEY_1)      { g_state.apply_preset(bitsmap::ProcessPreset::RetroPixel);     g_state.show_toast("PRESET: RETRO PIXEL"); }
    else if (key == GLFW_KEY_2) { g_state.apply_preset(bitsmap::ProcessPreset::AiGridSnap);     g_state.show_toast("PRESET: AI GRID SNAP"); }
    else if (key == GLFW_KEY_3) { g_state.apply_preset(bitsmap::ProcessPreset::GameBoy);        g_state.show_toast("PRESET: GAME BOY"); }
    else if (key == GLFW_KEY_4) { g_state.apply_preset(bitsmap::ProcessPreset::OneBitMac);      g_state.show_toast("PRESET: 1-BIT MAC"); }
    else if (key == GLFW_KEY_5) { g_state.apply_preset(bitsmap::ProcessPreset::DitherGradient); g_state.show_toast("PRESET: DITHER GRADIENT"); }
    else if (key == GLFW_KEY_G) { g_state.show_grid = !g_state.show_grid; }
    else if (key == GLFW_KEY_R) { g_state.reset_view(); }
    else if (key == GLFW_KEY_V) {
        g_state.view_mode = static_cast<bitsmap_app::ViewMode>((static_cast<int>(g_state.view_mode) + 1) % 3);
    }
}

void main_loop_frame() {
    const double now = glfwGetTime();
    const float dt = static_cast<float>(std::clamp(now - g_last_time, 0.001, 0.1));
    g_last_time = now;

    int win_w = 1320, win_h = 840;
    int fb_w = 1320, fb_h = 840;
    glfwGetWindowSize(g_window, &win_w, &win_h);
    glfwGetFramebufferSize(g_window, &fb_w, &fb_h);
    if (fb_w <= 0 || fb_h <= 0) {
#if defined(__EMSCRIPTEN__)
        glfwPollEvents();
#else
        glfwWaitEvents();
#endif
        return;
    }

    const float scale_x = (win_w > 0) ? (static_cast<float>(fb_w) / static_cast<float>(win_w)) : 1.0f;
    const float scale_y = (win_h > 0) ? (static_cast<float>(fb_h) / static_cast<float>(win_h)) : 1.0f;

    glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    g_ui.update_and_render(
        g_state,
        static_cast<float>(fb_w),
        static_cast<float>(fb_h),
        static_cast<float>(g_mouse_x) * scale_x,
        static_cast<float>(g_mouse_y) * scale_y,
        g_left_down,
        g_right_down,
        g_scroll_y,
        dt
    );
    g_scroll_y = 0.0f;

    bitsmap_app::UIAction act;
    while (g_ui.poll_action(act)) {
        switch (act.kind) {
            case bitsmap_app::UIActionKind::OpenFile:    handle_open_file();    break;
            case bitsmap_app::UIActionKind::CopyPng:     handle_copy_png();     break;
            case bitsmap_app::UIActionKind::SavePng:     handle_save_png();     break;
            case bitsmap_app::UIActionKind::SavePalette: handle_save_palette(); break;
            default: break;
        }
    }

    glfwSwapBuffers(g_window);
    glfwPollEvents();
}

} // namespace

#if defined(__EMSCRIPTEN__)
extern "C" {

EMSCRIPTEN_KEEPALIVE
void bitsmap_load_image_bytes(const uint8_t* data, int len, const char* name) {
    load_bytes(data, len, name ? std::string(name) : std::string("dropped_image.png"));
}

EMSCRIPTEN_KEEPALIVE
void bitsmap_resize(int w, int h) {
    if (g_window && w > 0 && h > 0) {
        glfwSetWindowSize(g_window, w, h);
    }
}

} // extern "C"
#endif

int main(int argc, char** argv) {
    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to initialize GLFW\n");
        return 1;
    }

    int init_w = 1320;
    int init_h = 840;
#if defined(__EMSCRIPTEN__)
    init_w = EM_ASM_INT({ return Math.max(320, window.innerWidth || 1320); });
    init_h = EM_ASM_INT({ return Math.max(240, window.innerHeight || 840); });
#endif

    g_window = glfwCreateWindow(init_w, init_h, "Bitsmap — Retro Pixel Art & Grid-Snap Studio", nullptr, nullptr);
    if (!g_window) {
        std::fprintf(stderr, "Failed to create GLFW window\n");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(g_window);
    glfwSwapInterval(1);

    glfwSetCursorPosCallback(g_window, cursor_pos_cb);
    glfwSetMouseButtonCallback(g_window, mouse_btn_cb);
    glfwSetScrollCallback(g_window, scroll_cb);
    glfwSetKeyCallback(g_window, key_cb);
#if !defined(__EMSCRIPTEN__)
    glfwSetDropCallback(g_window, drop_cb);
#endif

    g_ui.init_gl();
    g_last_time = glfwGetTime();

    bool loaded_initial = false;
#if !defined(__EMSCRIPTEN__)
    if (argc >= 2 && argv[1] && argv[1][0] != '\0') {
        loaded_initial = load_file_from_disk(std::filesystem::path(argv[1]));
    }
#endif
    if (!loaded_initial) {
        g_state.generate_demo_image();
    }

#if defined(__EMSCRIPTEN__)
    emscripten_set_main_loop(main_loop_frame, 0, 1);
#else
    while (!glfwWindowShouldClose(g_window)) {
        main_loop_frame();
    }
    g_ui.shutdown_gl();
    glfwDestroyWindow(g_window);
    glfwTerminate();
#endif
    return 0;
}
