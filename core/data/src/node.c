#include "tree.h"

#include <string.h>

static bool put_block(JuiData *data, uint32_t handle, JuiBytes bytes) {
    uint8_t *payload = jui_arena_reserve(&data->arena, handle, bytes.length);
    if (payload == 0) {
        return false;
    }
    if (bytes.length > 0) {
        memcpy(payload, bytes.bytes, bytes.length);
    }
    return true;
}

bool tree_set_key(JuiData *data, uint32_t node, JuiBytes key) {
    return put_block(data, node, key);
}

bool tree_set_text(JuiData *data, uint32_t node, JuiBytes text) {
    return put_block(data, jui_data_node_cap + node, text);
}

bool tree_bytes_equal(JuiBytes left, JuiBytes right) {
    if (left.length != right.length) {
        return false;
    }
    return left.length == 0 || memcmp(left.bytes, right.bytes, left.length) == 0;
}

uint32_t tree_member(const JuiData *data, uint32_t object, JuiBytes key) {
    uint32_t current = data->first[object];
    while (current != jui_data_none && !tree_bytes_equal(jui_data_key(data, current), key)) {
        current = data->next[current];
    }
    return current;
}

uint32_t tree_element(const JuiData *data, uint32_t array, uint32_t index) {
    uint32_t current = data->first[array];
    while (current != jui_data_none && data->slot[current] < index) {
        current = data->next[current];
    }
    return current != jui_data_none && data->slot[current] == index ? current : jui_data_none;
}

static JuiNumber trimmed(JuiNumber number) {
    while (number.scale > 0 && number.mantissa % jui_number_base == 0) {
        number.mantissa /= jui_number_base;
        number.scale--;
    }
    return number;
}

bool tree_same_scalar(const JuiData *data, uint32_t left, uint32_t right) {
    JuiKind kind = data->kind[left];
    if (kind != data->kind[right] || kind == jui_kind_object || kind == jui_kind_array) {
        return false;
    }
    JuiNumber one = trimmed(data->number[left]);
    JuiNumber two = trimmed(data->number[right]);
    if (one.mantissa != two.mantissa || one.scale != two.scale) {
        return false;
    }
    return kind != jui_kind_string || tree_bytes_equal(jui_data_text(data, left), jui_data_text(data, right));
}
