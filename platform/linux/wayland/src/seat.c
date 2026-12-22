#include <string.h>

#include "platform/linux/wayland/src/internal.h"

enum { release_version = 3, fixed_to_subpixel = fixed_unit / subpixel_unit, cursor_shape_device = 1 };

static void request_new(struct wayland_window *window, uint32_t object, uint32_t opcode, uint32_t handle) {
    wire_begin(&window->wire, object, opcode);
    wire_uint(&window->wire, handle);
    wire_end(&window->wire);
}

void seat_setup(struct wayland_window *window) {
    struct window_ids *ids = &window->ids;
    if (ids->text_manager != 0 && ids->seat != 0) {
        ids->text_input = window_new_id(window, kind_text_input);
        wire_begin(&window->wire, ids->text_manager, zwp_text_input_manager_v3_get_text_input);
        wire_uint(&window->wire, ids->text_input);
        wire_uint(&window->wire, ids->seat);
        wire_end(&window->wire);
    }
    clipboard_setup(window);
}

static void capabilities(struct wayland_window *window, uint32_t capabilities) {
    struct window_ids *ids = &window->ids;
    if ((capabilities & wl_seat_capability_pointer) != 0 && ids->pointer == 0) {
        ids->pointer = window_new_id(window, kind_pointer);
        request_new(window, ids->seat, wl_seat_get_pointer, ids->pointer);
        if (ids->cursor_manager != 0) {
            ids->cursor_device = window_new_id(window, kind_cursor_device);
            wire_begin(&window->wire, ids->cursor_manager, wp_cursor_shape_manager_v1_get_pointer);
            wire_uint(&window->wire, ids->cursor_device);
            wire_uint(&window->wire, ids->pointer);
            wire_end(&window->wire);
        }
    }
    if ((capabilities & wl_seat_capability_keyboard) != 0 && ids->keyboard == 0) {
        ids->keyboard = window_new_id(window, kind_keyboard);
        request_new(window, ids->seat, wl_seat_get_keyboard, ids->keyboard);
    }
}

void seat_event(struct wayland_window *window, uint32_t kind, struct wire_message *message) {
    if (kind == kind_seat && message->opcode == wl_seat_capabilities_event) {
        capabilities(window, message_uint(message));
    } else if (kind == kind_pointer) {
        pointer_event(window, message);
    } else if (kind == kind_keyboard) {
        keyboard_event(window, message);
    } else if (kind == kind_text_input) {
        text_input_event(window, message);
    }
}

static void read_position(struct wayland_window *window, struct wire_message *message) {
    window->pointer_across = message_int(message) / fixed_to_subpixel;
    window->pointer_down = message_int(message) / fixed_to_subpixel;
}

static void push_pointer(struct wayland_window *window, uint32_t kind, uint32_t button, bool pressed, const uint32_t *time_ms) {
    struct wayland_input input = {.kind = kind, .across = window->pointer_across, .down = window->pointer_down, .button = button, .pressed = pressed};
    input.timed = time_ms != NULL;
    input.time_ms = time_ms != NULL ? *time_ms : 0;
    input.modifiers = window->keys.modifiers;
    window_push(window, &input);
}

static void pointer_enter(struct wayland_window *window, struct wire_message *message) {
    window->pointer_serial = message_uint(message);
    message_uint(message);
    read_position(window, message);
    wayland_cursor(window, wayland_cursor_default);
    push_pointer(window, wayland_input_move, 0, false, NULL);
}

static void pointer_scroll(struct wayland_window *window, struct wire_message *message) {
    uint32_t time_ms = message_uint(message);
    uint32_t axis = message_uint(message);
    int32_t value = message_int(message) / fixed_to_subpixel;
    struct wayland_input input = {.kind = wayland_input_scroll, .across = window->pointer_across, .down = window->pointer_down};
    input.timed = true;
    input.time_ms = time_ms;
    input.button = axis;
    input.caret = value;
    window_push(window, &input);
}

void pointer_event(struct wayland_window *window, struct wire_message *message) {
    if (message->opcode == wl_pointer_enter_event) {
        pointer_enter(window, message);
    } else if (message->opcode == wl_pointer_leave_event) {
        push_pointer(window, wayland_input_leave, 0, false, NULL);
    } else if (message->opcode == wl_pointer_motion_event) {
        uint32_t time_ms = message_uint(message);
        read_position(window, message);
        push_pointer(window, wayland_input_move, 0, false, &time_ms);
    } else if (message->opcode == wl_pointer_button_event) {
        window->input_serial = message_uint(message);
        uint32_t time_ms = message_uint(message);
        uint32_t button = message_uint(message);
        push_pointer(window, wayland_input_button, button, message_uint(message) == wl_pointer_button_state_pressed, &time_ms);
    } else if (message->opcode == wl_pointer_axis_event) {
        pointer_scroll(window, message);
    }
}

void wayland_cursor(struct wayland_window *window, uint32_t shape) {
    if (window->ids.cursor_device == 0 || window->pointer_serial == 0) {
        return;
    }
    wire_begin(&window->wire, window->ids.cursor_device, wp_cursor_shape_device_v1_set_shape);
    wire_uint(&window->wire, window->pointer_serial);
    wire_uint(&window->wire, shape);
    wire_end(&window->wire);
}
