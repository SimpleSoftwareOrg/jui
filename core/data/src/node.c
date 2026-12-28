#include "tree.h"

#include <string.h>

static bool put_block(JuiData *data, uint32_t handle, const uint8_t *bytes, uint32_t length) {
    uint8_t *payload = jui_arena_reserve(&data->arena, handle, length);
    if (payload == 0) {
        return false;
    }
    if (length > 0) {
        memcpy(payload, bytes, length);
    }
    return true;
}

bool tree_set_key_raw(JuiData *data, uint32_t node, const uint8_t *bytes, uint32_t length) {
    return put_block(data, node, bytes, length);
}

bool tree_set_text_raw(JuiData *data, uint32_t node, const uint8_t *bytes, uint32_t length) {
    return put_block(data, jui_data_node_cap + node, bytes, length);
}

__attribute__((noinline)) bool tree_bytes_equal_raw(const uint8_t *left_bytes, uint32_t left_length, const uint8_t *right_bytes, uint32_t right_length) {
    if (left_length != right_length) {
        return false;
    }
    return left_length == 0 || memcmp(left_bytes, right_bytes, left_length) == 0;
}

uint32_t tree_member_raw(const JuiData *data, uint32_t object, const uint8_t *bytes, uint32_t length) {
    uint32_t current = data->first[object];
    while (current != jui_data_none) {
        JuiBytes key = jui_data_key(data, current);
        if (tree_bytes_equal_raw(key.bytes, key.length, bytes, length)) {
            break;
        }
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
