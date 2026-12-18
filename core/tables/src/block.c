#include <string.h>

#include "block.h"

static const uint32_t hash_basis = 2166136261;
static const uint32_t hash_prime = 16777619;

uint32_t block_read_word(const uint8_t *bytes) {
    uint32_t word = 0;
    memcpy(&word, bytes, block_word);
    return word;
}

JuiBytes block_span(JuiBytes block, uint32_t *offset) {
    JuiBytes span = {0, 0};
    if (block.length - *offset < block_word) {
        *offset = block.length;
        return span;
    }
    uint32_t length = block_read_word(block.bytes + *offset);
    *offset += block_word;
    if (length > block.length - *offset) {
        *offset = block.length;
        return span;
    }
    span.bytes = block.bytes + *offset;
    span.length = length;
    *offset += length;
    return span;
}

JuiBytes block_field(JuiBytes block, uint32_t field) {
    JuiBytes span = {0, 0};
    if (block.length < block_word) {
        return span;
    }
    uint32_t mask = block_read_word(block.bytes);
    uint32_t offset = block_word;
    for (uint32_t i = 0; i <= field && offset < block.length; i++) {
        bool present = i >= sdk_slot_count || ((mask >> i) & 1) != 0;
        JuiBytes current = present ? block_span(block, &offset) : span;
        if (i == field) {
            return current;
        }
    }
    return span;
}

static JuiBytes field_of(const JuiComponent *component, uint32_t field) {
    if (field < sdk_slot_count) {
        return component->slots[field];
    }
    return field == block_field_children ? component->children : component->identifier;
}

static uint32_t block_size(const JuiComponent *component, uint32_t *mask) {
    uint32_t size = block_word;
    *mask = 0;
    for (uint32_t field = 0; field <= block_field_id; field++) {
        JuiBytes bytes = field_of(component, field);
        if (field >= sdk_slot_count || bytes.length > 0) {
            size += block_word + bytes.length;
            *mask |= field < sdk_slot_count ? (uint32_t)1 << field : 0;
        }
    }
    return size;
}

static uint8_t *put_span(uint8_t *cursor, JuiBytes bytes) {
    memcpy(cursor, &bytes.length, block_word);
    if (bytes.length > 0) {
        memcpy(cursor + block_word, bytes.bytes, bytes.length);
    }
    return cursor + block_word + bytes.length;
}

bool block_write(JuiTables *tables, uint32_t row, const JuiComponent *component) {
    uint32_t mask = 0;
    uint32_t size = block_size(component, &mask);
    uint8_t *cursor = jui_arena_reserve(&tables->arena, row, size);
    if (cursor == 0) {
        return false;
    }
    memcpy(cursor, &mask, block_word);
    cursor += block_word;
    for (uint32_t field = 0; field <= block_field_id; field++) {
        JuiBytes bytes = field_of(component, field);
        if (field >= sdk_slot_count || bytes.length > 0) {
            cursor = put_span(cursor, bytes);
        }
    }
    return true;
}

uint32_t block_hash(uint32_t surface, JuiBytes identifier) {
    uint32_t hash = (hash_basis ^ surface) * hash_prime;
    for (uint32_t i = 0; i < identifier.length; i++) {
        hash = (hash ^ identifier.bytes[i]) * hash_prime;
    }
    return hash;
}
