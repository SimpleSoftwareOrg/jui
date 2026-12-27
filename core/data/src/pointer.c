#include "core/data/data.h"

enum {
    decimal = 10,
    digits_cap = 10
};

static const uint8_t digit_bytes[] = "0123456789";

typedef struct {
    uint8_t *bytes;
    uint32_t capacity;
    uint32_t length;
    bool fits;
} Pointer;

static void put_byte(Pointer *pointer, uint8_t byte) {
    if (pointer->length >= pointer->capacity) {
        pointer->fits = false;
        return;
    }
    pointer->bytes[pointer->length] = byte;
    pointer->length++;
}

static void put_key(Pointer *pointer, JuiBytes key) {
    for (uint32_t i = 0; i < key.length; i++) {
        bool escaped = key.bytes[i] == '~' || key.bytes[i] == '/';
        if (escaped) {
            put_byte(pointer, '~');
        }
        put_byte(pointer, escaped ? (key.bytes[i] == '~' ? '0' : '1') : key.bytes[i]);
    }
}

static void put_index(Pointer *pointer, uint32_t index) {
    uint8_t digits[digits_cap];
    uint32_t count = 0;
    uint32_t rest = index;
    do {
        digits[count] = digit_bytes[rest % decimal];
        count++;
        rest /= decimal;
    } while (rest > 0 && count < digits_cap);
    for (uint32_t i = count; i > 0; i--) {
        put_byte(pointer, digits[i - 1]);
    }
}

static uint32_t index_of(const JuiData *data, uint32_t node) {
    uint32_t index = 0;
    uint32_t current = data->first[data->parent[node]];
    for (uint32_t step = 0; current != node && current != jui_data_none && step < jui_data_node_cap; step++) {
        current = data->next[current];
        index++;
    }
    return index;
}

static void put_segment(Pointer *pointer, const JuiData *data, uint32_t node) {
    put_byte(pointer, '/');
    if (data->kind[data->parent[node]] == jui_kind_array) {
        put_index(pointer, index_of(data, node));
    } else {
        put_key(pointer, jui_data_key(data, node));
    }
}

static uint32_t ancestors(const JuiData *data, uint32_t node, uint32_t *chain) {
    uint32_t count = 0;
    uint32_t current = node;
    while (current < jui_data_node_cap && data->parent[current] != jui_data_none && count < jui_data_segment_cap) {
        chain[count] = current;
        count++;
        current = data->parent[current];
    }
    bool rooted = current < jui_data_node_cap && data->parent[current] == jui_data_none;
    return rooted ? count : jui_data_segment_cap + 1;
}

__attribute__((minsize)) bool jui_data_pointer(const JuiData *data, uint32_t node, uint8_t *out, uint32_t *length) {
    uint32_t chain[jui_data_segment_cap];
    uint32_t count = ancestors(data, node, chain);
    Pointer pointer = {out, *length, 0, count <= jui_data_segment_cap};
    for (uint32_t i = count; pointer.fits && i > 0; i--) {
        put_segment(&pointer, data, chain[i - 1]);
    }
    *length = pointer.length;
    return pointer.fits;
}
