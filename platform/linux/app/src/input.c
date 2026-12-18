#include <string.h>

#include "app.h"

enum {
    pixel = 64,
    left_button = 0x110,
    double_click_ms = 400,
    key_backspace = 0xff08,
    key_delete = 0xffff,
    key_left = 0xff51,
    key_right = 0xff53,
    key_home = 0xff50,
    key_end = 0xff57,
    key_escape = 0xff1b,
    tail_mask = 0xC0,
    tail_mark = 0x80,
    control_limit = 0x20,
    delete_byte = 0x7f
};

uint32_t app_hit_at(const struct app_state *app, int32_t across, int32_t down) {
    for (uint32_t index = app->hit_count; index > 0; index--) {
        const struct app_hit *hit = &app->hits[index - 1];
        if (across >= hit->left && down >= hit->top && across < hit->left + hit->width && down < hit->top + hit->height) {
            return hit->kind;
        }
    }
    return hit_none;
}

static uint32_t edges_at(const struct app_state *app, int32_t across, int32_t down) {
    uint32_t edges = wayland_edge_none;
    edges |= across < app_border ? wayland_edge_left : 0;
    edges |= across >= app->size.width - app_border ? wayland_edge_right : 0;
    edges |= down < app_border ? wayland_edge_top : 0;
    edges |= down >= app->size.height - app_border ? wayland_edge_bottom : 0;
    return edges;
}

static uint32_t cursor_for(uint32_t edges, uint32_t hit) {
    static const uint32_t shapes[16] = {wayland_cursor_default, wayland_cursor_north, wayland_cursor_south, wayland_cursor_default,
                                        wayland_cursor_west, wayland_cursor_north_west, wayland_cursor_south_west, wayland_cursor_default,
                                        wayland_cursor_east, wayland_cursor_north_east, wayland_cursor_south_east};
    if (edges != wayland_edge_none) {
        return shapes[edges];
    }
    return hit == hit_field ? wayland_cursor_text : (hit == hit_button ? wayland_cursor_pointer : wayland_cursor_default);
}

static void press(struct app_state *app, int32_t across, int32_t down) {
    uint32_t edges = edges_at(app, across, down);
    uint32_t hit = app_hit_at(app, across, down);
    int64_t now = app->now;
    bool twice = now - app->pointer.last_click < double_click_ms;
    app->pointer.last_click = now;
    app->field_focused = hit == hit_field;
    if (edges != wayland_edge_none) {
        wayland_resize(app->window, edges);
    } else if (hit == hit_title && twice) {
        wayland_toggle_maximized(app->window);
    } else if (hit == hit_title) {
        wayland_move(app->window);
    }
    app->pointer.pressed = true;
}

static void release(struct app_state *app, int32_t across, int32_t down) {
    uint32_t hit = app_hit_at(app, across, down);
    app->pointer.pressed = false;
    if (hit == hit_close) {
        app->running = false;
    } else if (hit == hit_maximize) {
        wayland_toggle_maximized(app->window);
    } else if (hit == hit_minimize) {
        wayland_minimize(app->window);
    } else if (hit == hit_button) {
        app->clicks++;
    }
}

void app_input(struct app_state *app, const struct wayland_input *input) {
    int32_t across = input->across / pixel;
    int32_t down = input->down / pixel;
    app->dirty = true;
    if (input->kind == wayland_input_move) {
        app->pointer.across = input->across;
        app->pointer.down = input->down;
        uint32_t hit = app_hit_at(app, across, down);
        app->hovered = hit;
        wayland_cursor(app->window, cursor_for(edges_at(app, across, down), hit));
    } else if (input->kind == wayland_input_leave) {
        app->hovered = hit_none;
    } else if (input->kind == wayland_input_button && input->button == left_button) {
        if (input->pressed) {
            press(app, across, down);
        } else {
            release(app, across, down);
        }
    } else {
        app_edit(app, input);
    }
}

static uint32_t previous_start(const struct app_state *app, uint32_t index) {
    while (index > 0) {
        index--;
        if (((uint8_t)app->field[index] & tail_mask) != tail_mark) {
            break;
        }
    }
    return index;
}

static uint32_t next_start(const struct app_state *app, uint32_t index) {
    while (index < app->field_length) {
        index++;
        if (index == app->field_length || ((uint8_t)app->field[index] & tail_mask) != tail_mark) {
            break;
        }
    }
    return index;
}

static void erase(struct app_state *app, uint32_t first, uint32_t end) {
    memmove(app->field + first, app->field + end, app->field_length - end);
    app->field_length -= end - first;
    app->caret = first;
}

static void insert(struct app_state *app, const char *text, uint32_t length) {
    if (length == 0 || (uint8_t)text[0] < control_limit || (uint8_t)text[0] == delete_byte || app->field_length + length > app_field_bytes) {
        return;
    }
    memmove(app->field + app->caret + length, app->field + app->caret, app->field_length - app->caret);
    memcpy(app->field + app->caret, text, length);
    app->field_length += length;
    app->caret += length;
}

static void key(struct app_state *app, const struct wayland_input *input) {
    if (input->keysym == key_backspace && app->caret > 0) {
        erase(app, previous_start(app, app->caret), app->caret);
    } else if (input->keysym == key_delete && app->caret < app->field_length) {
        erase(app, app->caret, next_start(app, app->caret));
    } else if (input->keysym == key_left) {
        app->caret = previous_start(app, app->caret);
    } else if (input->keysym == key_right) {
        app->caret = next_start(app, app->caret);
    } else if (input->keysym == key_home) {
        app->caret = 0;
    } else if (input->keysym == key_end) {
        app->caret = app->field_length;
    } else if (input->keysym == key_escape) {
        app->field_focused = false;
    } else if ((input->modifiers & (wayland_control | wayland_alt | wayland_super)) == 0) {
        insert(app, input->text, input->length);
    }
}

void app_edit(struct app_state *app, const struct wayland_input *input) {
    if (input->kind == wayland_input_focus && !input->pressed) {
        app->preedit_length = 0;
    }
    if (!app->field_focused) {
        return;
    }
    if (input->kind == wayland_input_key) {
        key(app, input);
    } else if (input->kind == wayland_input_text) {
        insert(app, input->text, input->length);
        app->preedit_length = 0;
    } else if (input->kind == wayland_input_preedit) {
        memcpy(app->preedit, input->text, input->length + 1);
        app->preedit_length = input->length;
    }
}
