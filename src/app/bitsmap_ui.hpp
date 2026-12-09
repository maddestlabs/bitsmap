#pragma once

#include "app_state.hpp"

#include <cstdint>
#include <queue>
#include <string>
#include <vector>

namespace bitsmap_app {

enum class UIActionKind : uint8_t {
    None = 0,
    OpenFile,
    CopyPng,
    SavePng,
    SavePalette
};

struct UIAction {
    UIActionKind kind = UIActionKind::None;
};

class BitsmapUI {
public:
    BitsmapUI();
    ~BitsmapUI();

    void init_gl();
    void shutdown_gl();

    void update_and_render(AppState& state,
                           float fb_w,
                           float fb_h,
                           float mouse_x,
                           float mouse_y,
                           bool mouse_down,
                           bool right_down,
                           float scroll_y,
                           float dt);

    bool poll_action(UIAction& out);

private:
    void upload_textures(AppState& state);
    void render_canvas_viewport(AppState& state, float x, float y, float w, float h, float fb_h);

    std::vector<uint8_t> clay_memory_;
    bool clay_initialized_ = false;
    bool gl_initialized_ = false;

    uint32_t src_tex_ = 0;
    uint32_t out_tex_ = 0;
    uint32_t font_tex_ = 0;
    uint32_t checker_tex_ = 0;

    // Input tracking
    bool prev_mouse_down_ = false;
    bool prev_right_down_ = false;
    float prev_mouse_x_ = 0.0f;
    float prev_mouse_y_ = 0.0f;

    // Active drag states
    int active_slider_ = -1;
    bool dragging_split_ = false;
    bool panning_canvas_ = false;

    // Last computed canvas rect
    float canvas_x_ = 304.0f;
    float canvas_y_ = 46.0f;
    float canvas_w_ = 900.0f;
    float canvas_h_ = 700.0f;

    // Scratch string pool for dynamic Clay labels (valid for 1 frame)
    std::vector<std::string> frame_strings_;
    std::queue<UIAction> actions_;
};

} // namespace bitsmap_app
