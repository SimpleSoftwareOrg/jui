#include "core/data/data.h"

#include "path.h"
#include "tree.h"

__attribute__((minsize)) void jui_data_init(JuiData *data) {
    JuiArenaStorage storage = {data->bytes, jui_data_arena_capacity, data->offsets, jui_data_handle_cap};
    jui_arena_init(&data->arena, storage);
    for (uint32_t node = 0; node < jui_data_node_cap; node++) {
        data->kind[node] = jui_kind_absent;
        data->next[node] = node + 1;
    }
    data->next[jui_data_node_cap - 1] = jui_data_none;
    for (uint32_t surface = 0; surface < jui_data_surface_cap; surface++) {
        data->roots[surface] = jui_data_none;
    }
    data->free_head = 0;
    data->used = 0;
}

uint32_t jui_data_root(const JuiData *data, uint32_t surface) {
    return surface < jui_data_surface_cap ? data->roots[surface] : jui_data_none;
}

JuiDataStatus jui_data_open(JuiData *data, uint32_t surface) {
    if (surface >= jui_data_surface_cap) {
        return jui_data_invalid;
    }
    jui_data_close(data, surface);
    data->roots[surface] = tree_alloc(data, jui_kind_object);
    return data->roots[surface] == jui_data_none ? jui_data_full : jui_data_ok;
}

void jui_data_close(JuiData *data, uint32_t surface) {
    if (surface < jui_data_surface_cap) {
        tree_free(data, data->roots[surface]);
        data->roots[surface] = jui_data_none;
    }
}

static uint32_t member_by_segment(const JuiData *data, uint32_t object, const uint8_t *bytes, uint32_t length) {
    uint32_t current = data->first[object];
    while (current != jui_data_none) {
        JuiBytes key = jui_data_key(data, current);
        if (path_is_key_raw(bytes, length, key.bytes, key.length)) {
            break;
        }
        current = data->next[current];
    }
    return current;
}

uint32_t tree_step_raw(const JuiData *data, uint32_t node, const uint8_t *bytes, uint32_t length) {
    uint32_t index = 0;
    if (path_forbidden_raw(bytes, length)) {
        return jui_data_none;
    }
    if (data->kind[node] == jui_kind_object) {
        return member_by_segment(data, node, bytes, length);
    }
    if (data->kind[node] == jui_kind_array && path_index_below_raw(bytes, length, &index, tree_index_limit(data, node))) {
        return tree_element(data, node, index);
    }
    return jui_data_none;
}

static uint32_t top_of(const JuiData *data, uint32_t node) {
    while (data->parent[node] != jui_data_none) {
        node = data->parent[node];
    }
    return node;
}

uint32_t jui_data_find_raw(const JuiData *data, uint32_t base, const uint8_t *bytes, uint32_t length) {
    if (base >= jui_data_node_cap || data->kind[base] == jui_kind_absent) {
        return jui_data_none;
    }
    uint32_t node = length > 0 && bytes[0] == '/' ? top_of(data, base) : base;
    uint32_t offset = 0;
    JuiBytes segment = {0, 0};
    while (node != jui_data_none && path_next_raw(bytes, length, &offset, &segment)) {
        node = tree_step_raw(data, node, segment.bytes, segment.length);
    }
    return node;
}

JuiKind jui_data_kind(const JuiData *data, uint32_t node) {
    return node < jui_data_node_cap ? data->kind[node] : jui_kind_absent;
}

bool jui_data_flag(const JuiData *data, uint32_t node) {
    return jui_data_kind(data, node) == jui_kind_bool && data->number[node].mantissa != 0;
}

bool jui_data_secret(const JuiData *data, uint32_t node) {
    return jui_data_kind(data, node) == jui_kind_string && data->count[node] != 0;
}

__attribute__((minsize)) uint32_t jui_data_hide(JuiData *data, uint32_t node) {
    if (jui_data_kind(data, node) != jui_kind_string || data->count[node] != 0) {
        return 0;
    }
    data->count[node] = 1;
    return 1 + jui_data_text(data, node).length;
}

JuiNumber jui_data_number(const JuiData *data, uint32_t node) {
    JuiNumber zero = {0, 0};
    return jui_data_kind(data, node) == jui_kind_number ? data->number[node] : zero;
}

static JuiBytes block(const JuiData *data, uint32_t handle) {
    JuiBytes bytes = {jui_arena_payload(&data->arena, handle), jui_arena_length(&data->arena, handle)};
    return bytes;
}

JuiBytes jui_data_text(const JuiData *data, uint32_t node) {
    JuiBytes none = {0, 0};
    return jui_data_kind(data, node) == jui_kind_string ? block(data, jui_data_node_cap + node) : none;
}

JuiBytes jui_data_key(const JuiData *data, uint32_t node) {
    JuiBytes none = {0, 0};
    return node < jui_data_node_cap ? block(data, node) : none;
}

uint32_t jui_data_count(const JuiData *data, uint32_t node) {
    JuiKind kind = jui_data_kind(data, node);
    return kind == jui_kind_object || kind == jui_kind_array ? data->count[node] : 0;
}

uint32_t jui_data_item(const JuiData *data, uint32_t node, uint32_t index) {
    JuiKind kind = jui_data_kind(data, node);
    if (kind == jui_kind_array) {
        return tree_element(data, node, index);
    }
    uint32_t current = kind == jui_kind_object ? data->first[node] : jui_data_none;
    for (uint32_t i = 0; i < index && current != jui_data_none; i++) {
        current = data->next[current];
    }
    return current;
}

__attribute__((noinline)) uint32_t jui_data_declared(const JuiData *data, uint32_t node) {
    if (jui_data_kind(data, node) != jui_kind_array || data->number[node].scale > jui_data_length_cap) {
        return 0;
    }
    return data->number[node].scale;
}

uint32_t tree_index_limit(const JuiData *data, uint32_t array) {
    uint32_t declared = jui_data_declared(data, array);
    return declared > jui_data_index_limit ? declared - 1 : jui_data_index_limit;
}

uint32_t jui_data_nodes_used(const JuiData *data) {
    return data->used;
}
