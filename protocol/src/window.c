#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static const char length_message[] = "juiWindow length must be a positive integer";
static const char offset_message[] = "juiWindow offset must be a non-negative integer";
static const char length_path[] = "/juiWindow/length";
static const char value_path[] = "/value";

uint32_t window_begin(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "juiWindow must be an object");
    }
    protocol->message.has_window = true;
    frame_push(protocol, context_window, false);
    return 0;
}

uint32_t window_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    if (text_is(key, "offset")) {
        frame->current = slot_offset;
        return 0;
    }
    if (text_is(key, "length")) {
        frame->current = slot_length;
        return 0;
    }
    return unknown_key(protocol, frame, "Unknown juiWindow field");
}

static uint32_t length_value(Protocol *protocol, uint32_t parsed, uint32_t value) {
    const ProtocolLimit *limit = &protocol_limits[protocol_limit_window_length];
    if (parsed == index_invalid || (parsed == index_valid && value == 0)) {
        return protocol_fail(protocol, records_code_validation_failed, length_message);
    }
    if (parsed == index_too_large || value > limit->value) {
        return protocol_fail(protocol, limit->code, limit->message);
    }
    protocol->message.window_length = value;
    return 0;
}

uint32_t window_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    uint32_t value = 0;
    uint32_t parsed = event->kind == json_event_number ? text_index(&text, &value) : index_invalid;
    if (frame->current == slot_length) {
        return length_value(protocol, parsed, value);
    }
    if (parsed == index_invalid) {
        return protocol_fail(protocol, records_code_validation_failed, offset_message);
    }
    protocol->message.window_offset = parsed == index_valid ? value : UINT32_MAX;
    return 0;
}

static uint32_t window_fail(Protocol *protocol, const char *path, const char *message) {
    ProtocolText text = {(const uint8_t *)path, text_size(path)};
    return protocol_fail_at(protocol, records_code_validation_failed, message, &text);
}

uint32_t window_apply(Protocol *protocol) {
    const ProtocolMessage *message = &protocol->message;
    uint32_t root = message->data_root;
    if (!message->has_window) {
        return 0;
    }
    if (message->window_length == 0) {
        return window_fail(protocol, length_path, length_message);
    }
    if (root == 0 || protocol->data.kind[root] != node_array) {
        return window_fail(protocol, value_path, "juiWindow value must be an array");
    }
    uint32_t offset = message->window_offset;
    if (offset > message->window_length || protocol->data.child_count[root] > message->window_length - offset) {
        return window_fail(protocol, value_path, "juiWindow items run past its length");
    }
    protocol->data.window_base[root] = message->window_offset;
    protocol->data.window_length[root] = message->window_length;
    return 0;
}
