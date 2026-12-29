#ifndef JUI_PLATFORM_LINUX_WAYLAND_H
#define JUI_PLATFORM_LINUX_WAYLAND_H

#include <stdbool.h>
#include <stdint.h>

enum wayland_limits { wayland_text_bytes = 128, wayland_input_capacity = 128, wayland_clip_bytes = 4352 };

enum wayland_input_kind {
    wayland_input_none = 0,
    wayland_input_move = 1,
    wayland_input_button = 2,
    wayland_input_scroll = 3,
    wayland_input_leave = 4,
    wayland_input_key = 5,
    wayland_input_text = 6,
    wayland_input_preedit = 7,
    wayland_input_focus = 8,
    wayland_input_paste = 9
};

enum wayland_modifier { wayland_shift = 1, wayland_control = 2, wayland_alt = 4, wayland_super = 8 };

enum wayland_edge {
    wayland_edge_none = 0,
    wayland_edge_top = 1,
    wayland_edge_bottom = 2,
    wayland_edge_left = 4,
    wayland_edge_right = 8
};

enum wayland_cursor {
    wayland_cursor_default = 1,
    wayland_cursor_pointer = 4,
    wayland_cursor_text = 9,
    wayland_cursor_move = 13,
    wayland_cursor_east = 18,
    wayland_cursor_north = 19,
    wayland_cursor_north_east = 20,
    wayland_cursor_north_west = 21,
    wayland_cursor_south = 22,
    wayland_cursor_south_east = 23,
    wayland_cursor_south_west = 24,
    wayland_cursor_west = 25,
    wayland_cursor_column = 30
};

struct wayland_input {
    uint32_t kind;
    int32_t across;
    int32_t down;
    uint32_t button;
    bool pressed;
    bool repeated;
    uint32_t keysym;
    uint32_t modifiers;
    char text[wayland_text_bytes];
    uint32_t length;
    int32_t caret;
    bool timed;
    uint32_t time_ms;
};

struct wayland_size {
    int32_t width;
    int32_t height;
    int32_t buffer_width;
    int32_t buffer_height;
    uint32_t scale;
};

struct wayland_window;

struct wayland_window *wayland_open(const char *title);
void wayland_close(struct wayland_window *window);
int wayland_fd(const struct wayland_window *window);
bool wayland_dispatch(struct wayland_window *window, int32_t waited_ms);
int32_t wayland_wait_ms(const struct wayland_window *window);
bool wayland_next_input(struct wayland_window *window, struct wayland_input *input);
bool wayland_closed(const struct wayland_window *window);
bool wayland_ready(const struct wayland_window *window);
struct wayland_size wayland_size(const struct wayland_window *window);
uint8_t *wayland_pixels(struct wayland_window *window);
bool wayland_present(struct wayland_window *window);
void wayland_move(struct wayland_window *window);
void wayland_resize(struct wayland_window *window, uint32_t edges);
void wayland_toggle_maximized(struct wayland_window *window);
void wayland_minimize(struct wayland_window *window);
void wayland_cursor(struct wayland_window *window, uint32_t shape);
void wayland_text_area(struct wayland_window *window, int32_t across, int32_t down, int32_t height);
void wayland_text_secret(struct wayland_window *window, bool secret);
void wayland_text_secret_early(struct wayland_window *window);
void wayland_text_composes(struct wayland_window *window, bool composes);
bool wayland_copy(struct wayland_window *window, const uint8_t *text, uint32_t length);
bool wayland_paste(struct wayland_window *window);
bool wayland_pasteable(const struct wayland_window *window);
const uint8_t *wayland_pasted(const struct wayland_window *window, uint32_t *length);

#endif
