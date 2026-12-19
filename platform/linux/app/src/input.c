#include "app.h"
#include "platform/native/driver/driver.h"

enum { double_click_ms = 400, micros_per_ms = 1000 };

static uint32_t edges_at(const struct app_state *app, int32_t across, int32_t down) {
    uint32_t edges = wayland_edge_none;
    edges |= across < app_border ? wayland_edge_left : 0;
    edges |= across >= app->size.width - app_border ? wayland_edge_right : 0;
    edges |= down < app_border ? wayland_edge_top : 0;
    edges |= down >= app->size.height - app_border ? wayland_edge_bottom : 0;
    return edges;
}

static uint32_t cursor_for(uint32_t edges) {
    static const uint32_t shapes[16] = {wayland_cursor_default, wayland_cursor_north, wayland_cursor_south, wayland_cursor_default,
                                        wayland_cursor_west, wayland_cursor_north_west, wayland_cursor_south_west, wayland_cursor_default,
                                        wayland_cursor_east, wayland_cursor_north_east, wayland_cursor_south_east};
    return shapes[edges];
}

static void press_chrome(struct app_state *app, uint32_t edges, uint32_t hit) {
    int64_t now_ms = (int64_t)(app->now / micros_per_ms);
    bool twice = now_ms - app->pointer.last_click_ms < double_click_ms;
    app->pointer.last_click_ms = now_ms;
    if (edges != wayland_edge_none) {
        wayland_resize(app->window, edges);
    } else if (hit == hit_title && twice) {
        wayland_toggle_maximized(app->window);
    } else if (hit == hit_title) {
        wayland_move(app->window);
    }
}

static void release_chrome(struct app_state *app, uint32_t hit) {
    if (hit == hit_close) {
        app->running = false;
    } else if (hit == hit_maximize) {
        wayland_toggle_maximized(app->window);
    } else if (hit == hit_minimize) {
        wayland_minimize(app->window);
    }
}

static void to_content(struct app_state *app, const struct wayland_input *input) {
    LinuxInputPlace place = {app->now, app->size.scale, app_title_height * app_subpixel};
    uint32_t length = linux_input_event(&app->input, input, &place);
    client_input(linux_input_records(&app->input), length);
}

static void chrome_pointer(struct app_state *app, const struct wayland_input *input, uint32_t edges, uint32_t hit) {
    if (input->kind == wayland_input_move) {
        app->chrome.hovered = hit;
        wayland_cursor(app->window, cursor_for(edges));
    } else if (input->kind == wayland_input_button && input->button == linux_input_left_button) {
        if (input->pressed) {
            press_chrome(app, edges, hit);
        } else {
            release_chrome(app, hit);
        }
    }
}

static void pointer(struct app_state *app, const struct wayland_input *input) {
    int32_t across = input->across / app_subpixel;
    int32_t down = input->down / app_subpixel;
    uint32_t edges = edges_at(app, across, down);
    uint32_t hit = app_hit_at(app, across, down);
    bool content = edges == wayland_edge_none && hit == hit_none && down >= app_title_height;
    bool held = app->pointer.in_content;
    if (input->kind == wayland_input_button && input->button == linux_input_left_button) {
        app->pointer.in_content = input->pressed && content;
    }
    if (content || held) {
        app->chrome.hovered = hit_none;
        to_content(app, input);
        return;
    }
    chrome_pointer(app, input, edges, hit);
}

static void paste(struct app_state *app) {
    uint32_t length = 0;
    const uint8_t *text = wayland_pasted(app->window, &length);
    for (uint32_t taken = 0, offset = 0; offset < length; offset += taken) {
        uint32_t used = linux_input_paste(&app->input, text + offset, length - offset, app->now, &taken);
        client_input(linux_input_records(&app->input), used);
        if (taken == 0) {
            return;
        }
    }
}

void app_clipboard(struct app_state *app) {
    uint32_t requests = driver_requests();
    JuiBytes selected = driver_clip();
    if ((requests & jui_request_copy) != 0 && selected.length > 0) {
        app->copies += wayland_copy(app->window, selected.bytes, selected.length) ? 1u : 0u;
    }
    if ((requests & jui_request_paste) != 0) {
        app->pastes += wayland_paste(app->window) ? 1u : 0u;
    }
}

void app_input(struct app_state *app, const struct wayland_input *input) {
    app->dirty = true;
    switch (input->kind) {
    case wayland_input_move:
    case wayland_input_button:
    case wayland_input_scroll: pointer(app, input); break;
    case wayland_input_leave:
        app->chrome.hovered = hit_none;
        to_content(app, input);
        break;
    case wayland_input_focus: break;
    case wayland_input_paste: paste(app); break;
    default: to_content(app, input); break;
    }
}

void app_viewport(struct app_state *app) {
    uint32_t length = linux_input_viewport(&app->input, &app->size, app_title_height * app_subpixel, app->now);
    client_input(linux_input_records(&app->input), length);
    length = linux_input_preferences(&app->input, app->options.mode, app->now);
    client_input(linux_input_records(&app->input), length);
}
