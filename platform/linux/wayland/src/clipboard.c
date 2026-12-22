#define _GNU_SOURCE 1

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "platform/linux/wayland/src/internal.h"

static const char *const text_types[] = {"text/plain;charset=utf-8", "text/plain", "UTF8_STRING", "TEXT", "STRING"};
static const size_t text_type_count = sizeof text_types / sizeof text_types[0];

static bool text_type(struct wire_text type) {
    for (size_t index = 0; index < text_type_count && type.bytes != NULL; index++) {
        if (strlen(text_types[index]) == type.length && memcmp(text_types[index], type.bytes, type.length) == 0) {
            return true;
        }
    }
    return false;
}

static void destroy(struct wayland_window *window, uint32_t object, uint32_t opcode) {
    if (object != 0) {
        wire_begin(&window->wire, object, opcode);
        wire_end(&window->wire);
    }
}

void clipboard_setup(struct wayland_window *window) {
    struct window_ids *ids = &window->ids;
    if (ids->data_manager == 0 || ids->seat == 0 || ids->data_device != 0) {
        return;
    }
    ids->data_device = window_new_id(window, kind_data_device);
    wire_begin(&window->wire, ids->data_manager, wl_data_device_manager_get_data_device);
    wire_uint(&window->wire, ids->data_device);
    wire_uint(&window->wire, ids->seat);
    wire_end(&window->wire);
}

static void selection(struct wayland_window *window, uint32_t offer) {
    struct window_clipboard *clipboard = &window->clipboard;
    if (clipboard->offer != 0 && clipboard->offer != offer) {
        destroy(window, clipboard->offer, wl_data_offer_destroy);
    }
    clipboard->offer_text = offer != 0 && offer == clipboard->incoming && clipboard->incoming_text;
    clipboard->offer = offer;
    clipboard->incoming = 0;
    clipboard->copying = false;
}

static void device_event(struct wayland_window *window, struct wire_message *message) {
    struct window_clipboard *clipboard = &window->clipboard;
    if (message->opcode == wl_data_device_data_offer_event) {
        if (clipboard->incoming != 0 && clipboard->incoming != clipboard->offer) {
            destroy(window, clipboard->incoming, wl_data_offer_destroy);
        }
        clipboard->incoming = message_uint(message);
        clipboard->incoming_text = false;
    } else if (message->opcode == wl_data_device_selection_event) {
        selection(window, message_uint(message));
    }
}

static void write_all(int file, const uint8_t *bytes, uint32_t length) {
    uint32_t done = 0;
    while (done < length) {
        ssize_t written = write(file, bytes + done, length - done);
        if (written <= 0 && errno != EINTR) {
            return;
        }
        done += written > 0 ? (uint32_t)written : 0u;
    }
}

static void source_event(struct wayland_window *window, struct wire_message *message) {
    if (message->opcode == wl_data_source_send_event) {
        struct wire_text type = message_string(message);
        int file = wire_take_fd(&window->wire);
        if (file >= 0 && text_type(type)) {
            write_all(file, window->clipboard.copied, window->clipboard.copied_length);
        }
        if (file >= 0) {
            close(file);
        }
    } else if (message->opcode == wl_data_source_cancelled_event && message->object == window->ids.data_source) {
        destroy(window, window->ids.data_source, wl_data_source_destroy);
        window->kinds[window->ids.data_source] = kind_dead;
        window->ids.data_source = 0;
    }
}

bool clipboard_event(struct wayland_window *window, uint32_t kind, struct wire_message *message) {
    struct window_clipboard *clipboard = &window->clipboard;
    bool offered = message->object != 0 && (message->object == clipboard->incoming || message->object == clipboard->offer);
    if (offered && message->opcode == wl_data_offer_offer_event && message->object == clipboard->incoming) {
        clipboard->incoming_text = clipboard->incoming_text || text_type(message_string(message));
    } else if (kind == kind_data_device) {
        device_event(window, message);
    } else if (kind == kind_data_source) {
        source_event(window, message);
    }
    return offered || kind == kind_data_device || kind == kind_data_source;
}

static void offer_types(struct wayland_window *window) {
    for (size_t index = 0; index < text_type_count; index++) {
        wire_begin(&window->wire, window->ids.data_source, wl_data_source_offer);
        wire_string(&window->wire, text_types[index]);
        wire_end(&window->wire);
    }
}

bool wayland_copy(struct wayland_window *window, const uint8_t *text, uint32_t length) {
    struct window_ids *ids = &window->ids;
    if (ids->data_device == 0) {
        return false;
    }
    struct window_clipboard *clipboard = &window->clipboard;
    clipboard->copied_length = length < wayland_clip_bytes ? length : wayland_clip_bytes;
    memcpy(clipboard->copied, text, clipboard->copied_length);
    clipboard->copying = true;
    if (ids->data_source == 0) {
        ids->data_source = window_new_id(window, kind_data_source);
        wire_begin(&window->wire, ids->data_manager, wl_data_device_manager_create_data_source);
        wire_uint(&window->wire, ids->data_source);
        wire_end(&window->wire);
        offer_types(window);
    }
    wire_begin(&window->wire, ids->data_device, wl_data_device_set_selection);
    wire_uint(&window->wire, ids->data_source);
    wire_uint(&window->wire, window->input_serial);
    wire_end(&window->wire);
    return wire_flush(&window->wire);
}

static void paste_copied(struct wayland_window *window) {
    struct window_clipboard *clipboard = &window->clipboard;
    memcpy(clipboard->pasted, clipboard->copied, clipboard->copied_length);
    clipboard->pasted_length = clipboard->copied_length;
    struct wayland_input input = {.kind = wayland_input_paste, .length = clipboard->pasted_length};
    window_push(window, &input);
}

bool wayland_paste(struct wayland_window *window) {
    struct window_clipboard *clipboard = &window->clipboard;
    int ends[2] = {-1, -1};
    if (clipboard->copying && clipboard->reading < 0) {
        paste_copied(window);
        return true;
    }
    if (!wayland_pasteable(window) || pipe2(ends, O_CLOEXEC | O_NONBLOCK) != 0) {
        return false;
    }
    wire_begin(&window->wire, clipboard->offer, wl_data_offer_receive);
    wire_string(&window->wire, text_types[0]);
    wire_fd(&window->wire, ends[1]);
    wire_end(&window->wire);
    bool sent = wire_flush(&window->wire);
    close(ends[1]);
    clipboard->reading = ends[0];
    clipboard->pasted_length = 0;
    return sent;
}

static void finish_paste(struct wayland_window *window) {
    struct window_clipboard *clipboard = &window->clipboard;
    close(clipboard->reading);
    clipboard->reading = -1;
    struct wayland_input input = {.kind = wayland_input_paste, .length = clipboard->pasted_length};
    window_push(window, &input);
}

void clipboard_read(struct wayland_window *window) {
    struct window_clipboard *clipboard = &window->clipboard;
    while (clipboard->reading >= 0) {
        uint32_t room = wayland_clip_bytes - clipboard->pasted_length;
        ssize_t got = room == 0 ? 0 : read(clipboard->reading, clipboard->pasted + clipboard->pasted_length, room);
        if (got < 0 && (errno == EAGAIN || errno == EINTR)) {
            return;
        }
        if (got <= 0) {
            finish_paste(window);
            return;
        }
        clipboard->pasted_length += (uint32_t)got;
    }
}

bool wayland_pasteable(const struct wayland_window *window) {
    const struct window_clipboard *clipboard = &window->clipboard;
    return clipboard->offer != 0 && clipboard->offer_text && clipboard->reading < 0 && !clipboard->copying;
}

const uint8_t *wayland_pasted(const struct wayland_window *window, uint32_t *length) {
    *length = window->clipboard.pasted_length;
    return window->clipboard.pasted;
}
