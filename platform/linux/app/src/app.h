#ifndef JUI_PLATFORM_LINUX_APP_H
#define JUI_PLATFORM_LINUX_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "platform/linux/wayland/wayland.h"
#include "render/render.h"
#include "text/layout/layout.h"

enum app_limits {
    app_instance_capacity = 8192,
    app_field_bytes = 512,
    app_atlas_side = 512,
    app_title_height = 36,
    app_border = 6,
    app_button_width = 46,
    app_glyphs_per_frame = 24,
    app_face_count = 6,
    app_hit_capacity = 16
};

struct app_fonts {
    struct font_face faces[app_face_count];
    struct text_font regular;
    struct text_font strong;
};

enum app_hit_kind { hit_none = 0, hit_minimize, hit_maximize, hit_close, hit_title, hit_field, hit_button };

struct app_hit {
    uint32_t kind;
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
};

struct app_pointer {
    int32_t across;
    int32_t down;
    bool inside;
    bool pressed;
    int64_t last_click;
};

struct app_state {
    struct wayland_window *window;
    struct wayland_size size;
    struct text_atlas atlas;
    struct app_fonts fonts;
    struct render_list list;
    struct app_pointer pointer;
    struct app_hit hits[app_hit_capacity];
    uint32_t hit_count;
    uint32_t hovered;
    char field[app_field_bytes];
    uint32_t field_length;
    uint32_t caret;
    char preedit[wayland_text_bytes];
    uint32_t preedit_length;
    uint32_t clicks;
    uint32_t frames;
    int64_t now;
    uint32_t missing;
    bool field_focused;
    bool dirty;
    bool running;
    bool cpu;
};

int32_t app_pixels(const struct app_state *app, int32_t logical);
bool app_fonts_open(struct app_state *app);
void app_paint(struct app_state *app);
void app_input(struct app_state *app, const struct wayland_input *input);
void app_edit(struct app_state *app, const struct wayland_input *input);
uint32_t app_hit_at(const struct app_state *app, int32_t across, int32_t down);
void app_pin_lavapipe(void);
bool app_render_vulkan(struct app_state *app, uint8_t *pixels);
void app_render_cpu(struct app_state *app, uint8_t *pixels);
uint32_t app_render_stop(void);

#endif
