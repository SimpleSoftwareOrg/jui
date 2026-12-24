#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static const uint32_t value_owner = 0x80000000;

void nodes_open(Protocol *protocol) {
    ProtocolData *data = &protocol->data;
    data->free_head = 0;
    data->high_water = 1;
    data->live = 0;
    data->room_bytes = 0;
    data->kind[0] = node_free;
    data->window_base[0] = 0;
    data->window_length[0] = 0;
    arena_open(&data->arena, data->arena_bytes, protocol_value_arena_bytes);
}

static uint32_t take_node(ProtocolData *data) {
    uint32_t node = data->free_head;
    if (node != 0) {
        data->free_head = data->next_sibling[node];
    } else if (data->high_water <= protocol_node_cap) {
        node = data->high_water;
        data->high_water++;
    }
    return node;
}

uint32_t node_allocate(Protocol *protocol, uint32_t kind) {
    ProtocolData *data = &protocol->data;
    uint32_t node = take_node(data);
    if (node == 0) {
        return 0;
    }
    data->kind[node] = kind & UINT8_MAX;
    data->parent[node] = 0;
    data->first_child[node] = 0;
    data->last_child[node] = 0;
    data->next_sibling[node] = 0;
    data->child_count[node] = 0;
    data->key_block[node] = RECORDS_NONE;
    data->value_block[node] = RECORDS_NONE;
    data->window_base[node] = 0;
    data->window_length[node] = 0;
    data->live++;
    return node;
}

uint32_t node_free_count(const Protocol *protocol) {
    return protocol_node_cap - protocol->data.live;
}

static void node_release(Protocol *protocol, uint32_t node) {
    ProtocolData *data = &protocol->data;
    data->room_bytes -= room_node(protocol, node);
    data->kind[node] = node_free;
    data->next_sibling[node] = data->free_head & UINT16_MAX;
    data->free_head = node;
    data->live--;
}

void node_append_child(Protocol *protocol, uint32_t parent, uint32_t child) {
    ProtocolData *data = &protocol->data;
    data->parent[child] = parent & UINT16_MAX;
    data->next_sibling[child] = 0;
    if (data->last_child[parent] == 0) {
        data->first_child[parent] = child & UINT16_MAX;
    } else {
        data->next_sibling[data->last_child[parent]] = child & UINT16_MAX;
    }
    data->last_child[parent] = child & UINT16_MAX;
    data->child_count[parent]++;
}

static uint32_t previous_sibling(const Protocol *protocol, uint32_t child) {
    const ProtocolData *data = &protocol->data;
    uint32_t cursor = data->first_child[data->parent[child]];
    uint32_t previous = 0;
    while (cursor != 0 && cursor != child) {
        previous = cursor;
        cursor = data->next_sibling[cursor];
    }
    return previous;
}

void node_unlink(Protocol *protocol, uint32_t child) {
    ProtocolData *data = &protocol->data;
    uint32_t parent = data->parent[child];
    if (parent == 0) {
        return;
    }
    uint32_t previous = previous_sibling(protocol, child);
    if (previous == 0) {
        data->first_child[parent] = data->next_sibling[child];
    } else {
        data->next_sibling[previous] = data->next_sibling[child];
    }
    if (data->last_child[parent] == child) {
        data->last_child[parent] = previous & UINT16_MAX;
    }
    data->child_count[parent]--;
    data->parent[child] = 0;
    data->next_sibling[child] = 0;
}

void node_free_tree(Protocol *protocol, uint32_t root) {
    ProtocolData *data = &protocol->data;
    if (root == 0) {
        return;
    }
    node_unlink(protocol, root);
    uint32_t cursor = root;
    while (cursor != 0) {
        if (data->first_child[cursor] != 0) {
            cursor = data->first_child[cursor];
            continue;
        }
        uint32_t parent = data->parent[cursor];
        if (parent != 0) {
            data->first_child[parent] = data->next_sibling[cursor];
        }
        node_release(protocol, cursor);
        cursor = cursor == root ? 0 : parent;
    }
}

static void move_key(ProtocolData *data, uint32_t old_node, uint32_t new_node) {
    if (data->key_block[old_node] != RECORDS_NONE) {
        data->key_block[new_node] = data->key_block[old_node];
        arena_set_owner(&data->arena, data->key_block[new_node], new_node);
        data->key_block[old_node] = RECORDS_NONE;
    }
}

void node_replace(Protocol *protocol, uint32_t old_node, uint32_t new_node) {
    ProtocolData *data = &protocol->data;
    uint32_t parent = data->parent[old_node];
    uint32_t previous = previous_sibling(protocol, old_node);
    data->parent[new_node] = parent & UINT16_MAX;
    data->next_sibling[new_node] = data->next_sibling[old_node];
    if (previous == 0) {
        data->first_child[parent] = new_node & UINT16_MAX;
    } else {
        data->next_sibling[previous] = new_node & UINT16_MAX;
    }
    if (data->last_child[parent] == old_node) {
        data->last_child[parent] = new_node & UINT16_MAX;
    }
    move_key(data, old_node, new_node);
    data->parent[old_node] = 0;
    data->next_sibling[old_node] = 0;
    node_free_tree(protocol, old_node);
}

ProtocolText node_key(const Protocol *protocol, uint32_t node) {
    ProtocolText text = {NULL, 0};
    text.bytes = arena_text(&protocol->data.arena, protocol->data.key_block[node], &text.length);
    return text;
}

ProtocolText node_value(const Protocol *protocol, uint32_t node) {
    ProtocolText text = {NULL, 0};
    text.bytes = arena_text(&protocol->data.arena, protocol->data.value_block[node], &text.length);
    return text;
}

uint32_t node_member(const Protocol *protocol, uint32_t object, const ProtocolText *key) {
    for (uint32_t cursor = protocol->data.first_child[object]; cursor != 0; cursor = protocol->data.next_sibling[cursor]) {
        ProtocolText stored = node_key(protocol, cursor);
        if (stored.length == key->length && memcmp(stored.bytes, key->bytes, key->length) == 0) {
            return cursor;
        }
    }
    return 0;
}

uint32_t node_child_at(const Protocol *protocol, uint32_t array, uint32_t index) {
    uint32_t cursor = protocol->data.first_child[array];
    for (uint32_t i = 0; cursor != 0 && i < index; i++) {
        cursor = protocol->data.next_sibling[cursor];
    }
    return cursor;
}

bool node_set_text(Protocol *protocol, uint32_t node, const ProtocolText *text, bool is_value) {
    uint32_t block = arena_store(protocol, arena_values, text, node | (is_value ? value_owner : 0));
    if (block == RECORDS_NONE) {
        return false;
    }
    if (is_value) {
        protocol->data.value_block[node] = block;
    } else {
        protocol->data.key_block[node] = block;
    }
    protocol->data.room_bytes += is_value && protocol->data.kind[node] != node_string ? 0 : room_text(text->length);
    return true;
}

bool node_owns(const Protocol *protocol, uint32_t owner, uint32_t block) {
    uint32_t node = owner & ~value_owner;
    if (node == 0 || node > protocol_node_cap || protocol->data.kind[node] == node_free) {
        return false;
    }
    return (owner & value_owner) != 0 ? protocol->data.value_block[node] == block : protocol->data.key_block[node] == block;
}

void node_moved(Protocol *protocol, uint32_t owner, uint32_t block) {
    uint32_t node = owner & ~value_owner;
    if ((owner & value_owner) != 0) {
        protocol->data.value_block[node] = block;
    } else {
        protocol->data.key_block[node] = block;
    }
}
