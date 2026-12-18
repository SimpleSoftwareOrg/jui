#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static bool is_container(const Protocol *protocol, uint32_t node) {
    uint32_t kind = protocol->data.kind[node];
    return kind == node_object || kind == node_array;
}

static void write_scalar(ProtocolWriter *writer, const Protocol *protocol, uint32_t node) {
    uint32_t kind = protocol->data.kind[node];
    if (kind == node_string || kind == node_number) {
        ProtocolText text = node_value(protocol, node);
        if (kind == node_string) {
            writer_string(writer, text.bytes, text.length);
        } else {
            writer_raw(writer, text.bytes, text.length);
        }
        return;
    }
    writer_text(writer, kind == node_true ? "true" : kind == node_false ? "false" : "null");
}

static void enter_node(ProtocolWriter *writer, const Protocol *protocol, uint32_t node, uint32_t root) {
    uint32_t parent = protocol->data.parent[node];
    if (node != root && protocol->data.kind[parent] == node_object) {
        ProtocolText key = node_key(protocol, node);
        writer_string(writer, key.bytes, key.length);
        writer_raw(writer, ":", 1);
    }
    if (!is_container(protocol, node)) {
        write_scalar(writer, protocol, node);
        return;
    }
    writer_raw(writer, protocol->data.kind[node] == node_object ? "{" : "[", 1);
}

static void close_node(ProtocolWriter *writer, const Protocol *protocol, uint32_t node) {
    if (is_container(protocol, node)) {
        writer_raw(writer, protocol->data.kind[node] == node_object ? "}" : "]", 1);
    }
}

static uint32_t leave(ProtocolWriter *writer, const Protocol *protocol, uint32_t node, uint32_t root) {
    uint32_t cursor = node;
    while (cursor != root) {
        if (protocol->data.next_sibling[cursor] != 0) {
            writer_raw(writer, ",", 1);
            return protocol->data.next_sibling[cursor];
        }
        cursor = protocol->data.parent[cursor];
        close_node(writer, protocol, cursor);
    }
    return 0;
}

static void write_tree(ProtocolWriter *writer, const Protocol *protocol, uint32_t root) {
    uint32_t node = root;
    while (node != 0 && !writer->failed) {
        enter_node(writer, protocol, node, root);
        if (is_container(protocol, node) && protocol->data.first_child[node] != 0) {
            node = protocol->data.first_child[node];
            continue;
        }
        close_node(writer, protocol, node);
        node = leave(writer, protocol, node, root);
    }
}

uint32_t protocol_data_model(const Protocol *protocol, uint32_t surface, uint8_t *out, uint32_t capacity) {
    if (surface >= records_cap_surface || !protocol->surfaces.active[surface]) {
        return 0;
    }
    ProtocolWriter writer = {out, capacity, 0, false};
    write_tree(&writer, protocol, protocol->surfaces.data_root[surface]);
    return writer.failed ? 0 : writer.used;
}
