#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { core_block_head = 8, core_block_align = 4 };

uint32_t room_text(uint32_t length) {
    return core_block_head + (length + core_block_align - 1) / core_block_align * core_block_align;
}

static uint32_t room_key(const Protocol *protocol, uint32_t node) {
    return protocol->data.key_block[node] == RECORDS_NONE ? 0 : room_text(node_key(protocol, node).length);
}

static uint32_t room_value(const Protocol *protocol, uint32_t node) {
    return protocol->data.kind[node] == node_string ? room_text(node_value(protocol, node).length) : 0;
}

uint32_t room_node(const Protocol *protocol, uint32_t node) {
    return room_key(protocol, node) + room_value(protocol, node);
}

static uint32_t tree_next(const ProtocolData *data, uint32_t node, uint32_t top) {
    if (data->first_child[node] != 0) {
        return data->first_child[node];
    }
    while (node != top && data->next_sibling[node] == 0) {
        node = data->parent[node];
    }
    return node == top ? 0 : data->next_sibling[node];
}

static ProtocolRoom room_given_back(const Protocol *protocol, uint32_t top) {
    ProtocolRoom room = {0, 0};
    for (uint32_t node = top; node != 0; node = tree_next(&protocol->data, node, top)) {
        room.nodes++;
        room.bytes += room_value(protocol, node) + (node == top ? 0 : room_key(protocol, node));
    }
    return room;
}

bool room_enough(const Protocol *protocol, uint32_t replaced, const ProtocolRoom *more) {
    uint32_t kind = protocol->data.kind[protocol->message.data_root];
    bool emptied_first = kind == node_object || kind == node_array;
    ProtocolRoom back = room_given_back(protocol, replaced);
    uint32_t bytes = protocol->data.room_bytes + more->bytes - (emptied_first ? back.bytes : 0);
    return protocol->data.live + more->nodes - back.nodes <= records_cap_data_node && bytes <= records_cap_data_bytes;
}
