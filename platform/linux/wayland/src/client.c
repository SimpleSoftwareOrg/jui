#define _GNU_SOURCE 1

#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "platform/linux/wayland/src/internal.h"

enum { milliseconds = 1000, nanoseconds_per_ms = 1000000, open_wait_ms = 5000, no_wait = -1, paste_wait_ms = 5 };

static struct wayland_window single;

int64_t window_now_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec * milliseconds + now.tv_nsec / nanoseconds_per_ms;
}

uint32_t window_new_id(struct wayland_window *window, uint32_t kind) {
    for (uint32_t handle = display_id + 1; handle < object_capacity; handle++) {
        if (window->kinds[handle] == kind_free) {
            window->kinds[handle] = (uint8_t)kind;
            return handle;
        }
    }
    window->wire.failed = true;
    return 0;
}

void window_push(struct wayland_window *window, const struct wayland_input *input) {
    if (window->queue_count == wayland_input_capacity) {
        return;
    }
    window->queue[(window->queue_first + window->queue_count) % wayland_input_capacity] = *input;
    window->queue_count++;
}

bool wayland_next_input(struct wayland_window *window, struct wayland_input *input) {
    if (window->queue_count == 0) {
        return false;
    }
    *input = window->queue[window->queue_first];
    window->queue_first = (window->queue_first + 1) % wayland_input_capacity;
    window->queue_count--;
    if (input->kind == wayland_input_text) {
        window->text.taken_composing = false;
    } else if (input->kind == wayland_input_preedit) {
        window->text.taken_composing = input->length > 0;
    }
    return true;
}

static void display_event(struct wayland_window *window, struct wire_message *message) {
    if (message->opcode == wl_display_error_event) {
        uint32_t object = message_uint(message);
        uint32_t code = message_uint(message);
        struct wire_text text = message_string(message);
        fprintf(stderr, "wayland: error on object %u, code %u: %.*s\n", object, code, (int)text.length, text.bytes == NULL ? "" : text.bytes);
        window->closed = true;
    } else if (message->opcode == wl_display_delete_id_event) {
        uint32_t handle = message_uint(message);
        if (handle < object_capacity) {
            window->kinds[handle] = kind_free;
        }
    }
}

static void callback_event(struct wayland_window *window, uint32_t kind, uint32_t handle) {
    window->kinds[handle] = kind_dead;
    if (kind == kind_sync) {
        window->synced = true;
    } else {
        window->frame_pending = false;
    }
}

static void route(struct wayland_window *window, struct wire_message *message) {
    uint32_t kind = message->object < object_capacity ? window->kinds[message->object] : kind_free;
    if (clipboard_event(window, kind, message)) {
        return;
    }
    switch (kind) {
    case kind_display:
        display_event(window, message);
        break;
    case kind_registry:
        registry_global(window, message);
        break;
    case kind_sync:
    case kind_frame:
        callback_event(window, kind, message->object);
        break;
    case kind_buffer:
        buffers_release(window, message->object);
        break;
    case kind_seat:
    case kind_pointer:
    case kind_keyboard:
    case kind_text_input:
        seat_event(window, kind, message);
        break;
    default:
        surface_event(window, kind, message);
        break;
    }
}

bool wayland_dispatch(struct wayland_window *window, int32_t waited_ms) {
    struct pollfd watched = {window->wire.socket, POLLIN, 0};
    wire_flush(&window->wire);
    if (poll(&watched, 1, waited_ms) > 0 && !wire_receive(&window->wire)) {
        window->closed = true;
    }
    struct wire_message message;
    while (!window->closed && wire_next(&window->wire, &message)) {
        route(window, &message);
    }
    keyboard_repeat(window);
    clipboard_read(window);
    return wire_flush(&window->wire) && !window->closed;
}

int32_t wayland_wait_ms(const struct wayland_window *window) {
    if (window->clipboard.reading >= 0) {
        return paste_wait_ms;
    }
    if (window->keys.repeat_key == 0) {
        return no_wait;
    }
    int64_t left = window->keys.repeat_at - window_now_ms();
    return left < 0 ? 0 : (int32_t)left;
}

static bool roundtrip(struct wayland_window *window) {
    window->synced = false;
    wire_begin(&window->wire, display_id, wl_display_sync);
    wire_uint(&window->wire, window_new_id(window, kind_sync));
    wire_end(&window->wire);
    int64_t until = window_now_ms() + open_wait_ms;
    while (!window->synced && !window->closed && window_now_ms() < until) {
        wayland_dispatch(window, open_wait_ms);
    }
    return window->synced;
}

static bool wait_configure(struct wayland_window *window) {
    int64_t until = window_now_ms() + open_wait_ms;
    while (!window->configured && !window->closed && window_now_ms() < until) {
        wayland_dispatch(window, open_wait_ms);
    }
    return window->configured;
}

struct wayland_window *wayland_open(const char *title) {
    struct wayland_window *window = &single;
    memset(window, 0, sizeof *window);
    window->pool_file = -1;
    window->clipboard.reading = -1;
    window->scale = scale_unit;
    window->integer_scale = 1;
    if (!wire_connect(&window->wire)) {
        return NULL;
    }
    window->kinds[display_id] = kind_display;
    window->ids.registry = window_new_id(window, kind_registry);
    wire_begin(&window->wire, display_id, wl_display_get_registry);
    wire_uint(&window->wire, window->ids.registry);
    wire_end(&window->wire);
    if (!roundtrip(window) || window->ids.compositor == 0 || window->ids.shm == 0 || window->ids.wm_base == 0) {
        wayland_close(window);
        return NULL;
    }
    surface_setup(window, title);
    seat_setup(window);
    if (!wait_configure(window)) {
        wayland_close(window);
        return NULL;
    }
    return window;
}

int wayland_fd(const struct wayland_window *window) {
    return window->wire.socket;
}

bool wayland_closed(const struct wayland_window *window) {
    return window->closed || window->wire.failed;
}

bool wayland_ready(const struct wayland_window *window) {
    return window->configured && !window->frame_pending;
}
