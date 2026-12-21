#include <string.h>

#include "platform/linux/wayland/src/internal.h"

enum { default_width = 1024, default_height = 720, least_side = 160, buffer_scale_version = 3 };

static void request_new(struct wayland_window *window, uint32_t object, uint32_t opcode, uint32_t handle) {
    wire_begin(&window->wire, object, opcode);
    wire_uint(&window->wire, handle);
    wire_end(&window->wire);
}

static void request_pair(struct wayland_window *window, uint32_t object, uint32_t opcode, uint32_t first, uint32_t second) {
    wire_begin(&window->wire, object, opcode);
    wire_uint(&window->wire, first);
    wire_uint(&window->wire, second);
    wire_end(&window->wire);
}

static void request_text(struct wayland_window *window, uint32_t opcode, const char *text) {
    wire_begin(&window->wire, window->ids.toplevel, opcode);
    wire_string(&window->wire, text);
    wire_end(&window->wire);
}

static void request_plain(struct wayland_window *window, uint32_t object, uint32_t opcode) {
    wire_begin(&window->wire, object, opcode);
    wire_end(&window->wire);
}

static void scale_objects(struct wayland_window *window) {
    struct window_ids *ids = &window->ids;
    if (ids->viewporter != 0) {
        ids->viewport = window_new_id(window, kind_viewport);
        request_pair(window, ids->viewporter, wp_viewporter_get_viewport, ids->viewport, ids->surface);
    }
    if (ids->fraction_manager != 0 && ids->viewport != 0) {
        ids->fraction = window_new_id(window, kind_fraction);
        request_pair(window, ids->fraction_manager, wp_fractional_scale_manager_v1_get_fractional_scale, ids->fraction, ids->surface);
    }
}

void surface_setup(struct wayland_window *window, const char *title) {
    struct window_ids *ids = &window->ids;
    window->width = default_width;
    window->height = default_height;
    ids->surface = window_new_id(window, kind_surface);
    request_new(window, ids->compositor, wl_compositor_create_surface, ids->surface);
    ids->xdg_surface = window_new_id(window, kind_xdg_surface);
    request_pair(window, ids->wm_base, xdg_wm_base_get_xdg_surface, ids->xdg_surface, ids->surface);
    ids->toplevel = window_new_id(window, kind_toplevel);
    request_new(window, ids->xdg_surface, xdg_surface_get_toplevel, ids->toplevel);
    request_text(window, xdg_toplevel_set_title, title);
    request_text(window, xdg_toplevel_set_app_id, "org.simplesoftware.jui");
    request_pair(window, ids->toplevel, xdg_toplevel_set_min_size, least_side, least_side);
    scale_objects(window);
    request_plain(window, ids->surface, wl_surface_commit);
}

static void toplevel_configure(struct wayland_window *window, struct wire_message *message) {
    int32_t width = message_int(message);
    int32_t height = message_int(message);
    struct wire_text states = message_array(message);
    window->next_width = width > 0 ? width : window->width;
    window->next_height = height > 0 ? height : window->height;
    window->maximized = false;
    for (uint32_t offset = 0; offset + wire_word_bytes <= states.length; offset += wire_word_bytes) {
        uint32_t state = 0;
        memcpy(&state, states.bytes + offset, wire_word_bytes);
        window->maximized = window->maximized || state == xdg_toplevel_state_maximized;
    }
}

static void surface_configure(struct wayland_window *window, struct wire_message *message) {
    window->configure_serial = message_uint(message);
    if (window->next_width > 0 && window->next_height > 0) {
        window->width = window->next_width;
        window->height = window->next_height;
    }
    window->configured = true;
    wire_begin(&window->wire, window->ids.xdg_surface, xdg_surface_ack_configure);
    wire_uint(&window->wire, window->configure_serial);
    wire_end(&window->wire);
}

static void toplevel_event(struct wayland_window *window, struct wire_message *message) {
    if (message->opcode == xdg_toplevel_configure_event) {
        toplevel_configure(window, message);
    } else if (message->opcode == xdg_toplevel_close_event) {
        window->closed = true;
    }
}

void surface_event(struct wayland_window *window, uint32_t kind, struct wire_message *message) {
    if (kind == kind_wm_base && message->opcode == xdg_wm_base_ping_event) {
        wire_begin(&window->wire, window->ids.wm_base, xdg_wm_base_pong);
        wire_uint(&window->wire, message_uint(message));
        wire_end(&window->wire);
    } else if (kind == kind_xdg_surface && message->opcode == xdg_surface_configure_event) {
        surface_configure(window, message);
    } else if (kind == kind_toplevel) {
        toplevel_event(window, message);
    } else if (kind == kind_fraction && message->opcode == wp_fractional_scale_v1_preferred_scale_event) {
        uint32_t scale = message_uint(message);
        window->scale = scale > 0 ? scale : scale_unit;
    } else if (kind == kind_surface && message->opcode == wl_surface_preferred_buffer_scale_event) {
        int32_t scale = message_int(message);
        window->integer_scale = scale > 0 ? (uint32_t)scale : 1;
    }
}

struct wayland_size wayland_size(const struct wayland_window *window) {
    struct wayland_size size = {window->width, window->height, window->width, window->height, scale_unit};
    if (window->ids.fraction != 0) {
        size.scale = window->scale;
        size.buffer_width = (int32_t)(((int64_t)window->width * window->scale + scale_unit / 2) / scale_unit);
        size.buffer_height = (int32_t)(((int64_t)window->height * window->scale + scale_unit / 2) / scale_unit);
    } else {
        size.scale = window->integer_scale * scale_unit;
        size.buffer_width = window->width * (int32_t)window->integer_scale;
        size.buffer_height = window->height * (int32_t)window->integer_scale;
    }
    return size;
}

static void place_buffer(struct wayland_window *window, const struct window_buffer *buffer) {
    struct window_ids *ids = &window->ids;
    wire_begin(&window->wire, ids->surface, wl_surface_attach);
    wire_uint(&window->wire, buffer->handle);
    wire_int(&window->wire, 0);
    wire_int(&window->wire, 0);
    wire_end(&window->wire);
    wire_begin(&window->wire, ids->surface, wl_surface_damage_buffer);
    wire_int(&window->wire, 0);
    wire_int(&window->wire, 0);
    wire_int(&window->wire, buffer->width);
    wire_int(&window->wire, buffer->height);
    wire_end(&window->wire);
    if (ids->viewport != 0) {
        request_pair(window, ids->viewport, wp_viewport_set_destination, (uint32_t)window->width, (uint32_t)window->height);
    } else if (window->compositor_version >= buffer_scale_version) {
        wire_begin(&window->wire, ids->surface, wl_surface_set_buffer_scale);
        wire_int(&window->wire, (int32_t)window->integer_scale);
        wire_end(&window->wire);
    }
}

bool wayland_present(struct wayland_window *window) {
    struct window_buffer *buffer = &window->buffers[window->drawn];
    if (buffer->pixels == NULL || buffer->busy) {
        return false;
    }
    place_buffer(window, buffer);
    window->ids.frame = window_new_id(window, kind_frame);
    request_new(window, window->ids.surface, wl_surface_frame, window->ids.frame);
    request_plain(window, window->ids.surface, wl_surface_commit);
    buffer->busy = true;
    window->frame_pending = true;
    return wire_flush(&window->wire);
}

void wayland_move(struct wayland_window *window) {
    request_pair(window, window->ids.toplevel, xdg_toplevel_move, window->ids.seat, window->input_serial);
}

void wayland_resize(struct wayland_window *window, uint32_t edges) {
    wire_begin(&window->wire, window->ids.toplevel, xdg_toplevel_resize);
    wire_uint(&window->wire, window->ids.seat);
    wire_uint(&window->wire, window->input_serial);
    wire_uint(&window->wire, edges);
    wire_end(&window->wire);
}

void wayland_toggle_maximized(struct wayland_window *window) {
    request_plain(window, window->ids.toplevel, window->maximized ? xdg_toplevel_unset_maximized : xdg_toplevel_set_maximized);
}

void wayland_minimize(struct wayland_window *window) {
    request_plain(window, window->ids.toplevel, xdg_toplevel_set_minimized);
}
