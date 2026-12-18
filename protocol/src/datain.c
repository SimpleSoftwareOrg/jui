#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static uint32_t node_error(Protocol *protocol) {
    return protocol_fail(protocol, records_code_data_error, "Data model node cap reached");
}

static uint32_t kind_for(uint32_t event) {
    static const uint32_t kinds[] = {node_null, node_null, node_object, node_null, node_array, node_null, node_null,
                                     node_string, node_number, node_true, node_false, node_null};
    return event < sizeof kinds / sizeof kinds[0] ? kinds[event] : node_null;
}

static uint32_t fill_node(Protocol *protocol, uint32_t node, const JsonEvent *event) {
    uint32_t kind = kind_for(event->kind);
    protocol->data.kind[node] = kind & UINT8_MAX;
    if (kind == node_string || kind == node_number) {
        ProtocolText text = {event->text, event->length};
        if (!node_set_text(protocol, node, &text, true)) {
            return protocol_fail(protocol, records_code_data_error, "Data model arena cap reached");
        }
    }
    if (kind == node_object || kind == node_array) {
        ProtocolFrame *frame = frame_push(protocol, context_data, kind == node_array);
        frame->node = node;
    }
    return 0;
}

uint32_t data_begin(Protocol *protocol, const JsonEvent *event) {
    uint32_t node = node_allocate(protocol, node_null);
    if (node == 0) {
        return node_error(protocol);
    }
    protocol->message.data_root = node;
    protocol->message.has_value = true;
    return fill_node(protocol, node, event);
}

uint32_t data_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    uint32_t node = frame->pending;
    frame->pending = 0;
    if (frame->is_array) {
        node = node_allocate(protocol, node_null);
        if (node == 0) {
            return node_error(protocol);
        }
        node_append_child(protocol, frame->node, node);
    }
    return node == 0 ? 0 : fill_node(protocol, node, event);
}

uint32_t data_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    uint32_t existing = node_member(protocol, frame->node, key);
    if (existing != 0) {
        node_free_tree(protocol, existing);
    }
    uint32_t node = node_allocate(protocol, node_null);
    if (node == 0) {
        return node_error(protocol);
    }
    node_append_child(protocol, frame->node, node);
    if (!node_set_text(protocol, node, key, false)) {
        return protocol_fail(protocol, records_code_data_error, "Data model arena cap reached");
    }
    frame->pending = node;
    return 0;
}
