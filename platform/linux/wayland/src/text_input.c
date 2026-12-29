#include <string.h>

#include "platform/linux/wayland/src/internal.h"

enum { hint_hidden_text = 0x40, hint_sensitive_data = 0x80, caret_width = 1 };

static int32_t area_across;
static int32_t area_down;
static int32_t area_height;

static void request_plain(struct wayland_window *window, uint32_t opcode) {
    wire_begin(&window->wire, window->ids.text_input, opcode);
    wire_end(&window->wire);
}

static void send_area(struct wayland_window *window) {
    wire_begin(&window->wire, window->ids.text_input, zwp_text_input_v3_set_cursor_rectangle);
    wire_int(&window->wire, area_across);
    wire_int(&window->wire, area_down);
    wire_int(&window->wire, caret_width);
    wire_int(&window->wire, area_height);
    wire_end(&window->wire);
}

static void commit(struct wayland_window *window) {
    request_plain(window, zwp_text_input_v3_commit);
    window->text.commits++;
}

static void send_content(struct wayland_window *window) {
    bool secret = window->text.secret;
    wire_begin(&window->wire, window->ids.text_input, zwp_text_input_v3_set_content_type);
    wire_uint(&window->wire, secret ? hint_hidden_text | hint_sensitive_data : 0);
    wire_uint(&window->wire, secret ? zwp_text_input_v3_content_purpose_password : zwp_text_input_v3_content_purpose_normal);
    wire_end(&window->wire);
}

static void enable(struct wayland_window *window) {
    request_plain(window, zwp_text_input_v3_enable);
    send_content(window);
    send_area(window);
    commit(window);
    window->text.enabled = true;
    window->text.composing = false;
    window->text.taken_composing = false;
}

static void copy_text(struct wire_text text, char *target, uint32_t *length) {
    uint32_t kept = text.bytes == NULL ? 0 : (text.length < wayland_text_bytes - 1 ? text.length : wayland_text_bytes - 1);
    if (kept > 0) {
        memcpy(target, text.bytes, kept);
    }
    target[kept] = 0;
    *length = kept;
}

static void deliver(struct wayland_window *window) {
    struct window_text *text = &window->text;
    if (text->commit_length > 0) {
        struct wayland_input input = {.kind = wayland_input_text, .length = text->commit_length};
        memcpy(input.text, text->commit, text->commit_length + 1);
        window_push(window, &input);
    }
    if (text->preedit_changed) {
        struct wayland_input input = {.kind = wayland_input_preedit, .length = text->preedit_length, .caret = text->caret};
        memcpy(input.text, text->preedit, text->preedit_length + 1);
        window_push(window, &input);
    }
    text->composing = text->preedit_changed && text->preedit_length > 0;
    text->commit_length = 0;
    text->preedit_changed = false;
}

void text_input_event(struct wayland_window *window, struct wire_message *message) {
    struct window_text *text = &window->text;
    if (message->opcode == zwp_text_input_v3_enter_event) {
        enable(window);
    } else if (message->opcode == zwp_text_input_v3_leave_event) {
        request_plain(window, zwp_text_input_v3_disable);
        commit(window);
        text->enabled = false;
    } else if (message->opcode == zwp_text_input_v3_preedit_string_event) {
        copy_text(message_string(message), text->preedit, &text->preedit_length);
        text->caret = message_int(message);
        text->preedit_changed = true;
    } else if (message->opcode == zwp_text_input_v3_commit_string_event) {
        copy_text(message_string(message), text->commit, &text->commit_length);
    } else if (message->opcode == zwp_text_input_v3_done_event) {
        deliver(window);
    }
}

void wayland_text_area(struct wayland_window *window, int32_t across, int32_t down, int32_t height) {
    bool moved = across != area_across || down != area_down || height != area_height;
    area_across = across;
    area_down = down;
    area_height = height;
    if (moved && window->text.enabled && window->ids.text_input != 0) {
        send_area(window);
        commit(window);
    }
}

void wayland_text_secret(struct wayland_window *window, bool secret) {
    bool changed = window->text.secret != secret;
    window->text.secret = secret;
    if (changed && window->text.enabled) {
        enable(window);
        wire_flush(&window->wire);
    }
}

void wayland_text_secret_early(struct wayland_window *window) {
    if (!window->text.composing) {
        wayland_text_secret(window, true);
    }
}

void wayland_text_composes(struct wayland_window *window, bool composes) {
    if (window->text.taken_composing && !composes && window->text.enabled) {
        enable(window);
        wire_flush(&window->wire);
    }
}
