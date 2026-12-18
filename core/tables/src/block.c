#include <string.h>

#include "block.h"

typedef struct {
    uint8_t *out;
    uint32_t used;
    bool full;
} Staging;

uint32_t block_word_at(const uint8_t *bytes) {
    uint32_t word = 0;
    memcpy(&word, bytes, block_word);
    return word;
}

bool block_is_row(const JuiTables *tables, uint32_t row) {
    return row < jui_row_cap && tables->slot_of[row] != jui_row_none;
}

JuiBytes block_of(const JuiTables *tables, uint32_t row) {
    JuiBytes block = {0, 0};
    if (block_is_row(tables, row)) {
        block.bytes = jui_arena_payload(&tables->arena, row);
        block.length = jui_arena_length(&tables->arena, row);
    }
    return block;
}

static JuiBytes next_span(JuiBytes block, uint32_t *offset) {
    JuiBytes span = {0, 0};
    uint32_t remaining = block.length - *offset;
    uint32_t length = remaining >= block_word ? block_word_at(block.bytes + *offset) : UINT32_MAX;
    if (remaining < block_word || length > remaining - block_word) {
        *offset = block.length;
        return span;
    }
    span.bytes = block.bytes + *offset + block_word;
    span.length = length;
    *offset += block_word + length;
    return span;
}

JuiBytes block_field(JuiBytes block, uint32_t field) {
    JuiBytes none = {0, 0};
    uint32_t mask = block.length >= block_word ? block_word_at(block.bytes) : 0;
    uint32_t offset = block_word;
    for (uint32_t i = 0; i < jui_field_count && i <= field; i++) {
        JuiBytes span = (mask >> i & 1) != 0 ? next_span(block, &offset) : none;
        if (i == field) {
            return span;
        }
    }
    return none;
}

static void stage(Staging *staging, const void *bytes, uint32_t length) {
    if (staging->full || length > jui_row_block_cap - staging->used) {
        staging->full = true;
        return;
    }
    if (length > 0) {
        memcpy(staging->out + staging->used, bytes, length);
    }
    staging->used += length;
}

static uint32_t stage_fields(Staging *staging, JuiBytes block, uint32_t field, JuiBytes bytes) {
    uint32_t mask = 0;
    uint32_t bit = 1;
    for (uint32_t i = 0; i < jui_field_count; i++) {
        JuiBytes span = i == field ? bytes : block_field(block, i);
        if (span.length > 0) {
            mask |= bit << i;
            stage(staging, &span.length, block_word);
            stage(staging, span.bytes, span.length);
        }
    }
    return mask;
}

bool block_replace(JuiTables *tables, uint32_t row, uint32_t field, JuiBytes bytes) {
    Staging staging = {tables->staging, block_word, false};
    uint32_t mask = stage_fields(&staging, block_of(tables, row), field, bytes);
    memcpy(tables->staging, &mask, block_word);
    if (staging.full) {
        return false;
    }
    uint8_t *target = jui_arena_reserve(&tables->arena, row, staging.used);
    if (target == 0) {
        return false;
    }
    memcpy(target, tables->staging, staging.used);
    return true;
}

bool block_clear(JuiTables *tables, uint32_t row) {
    uint32_t mask = 0;
    uint8_t *target = jui_arena_reserve(&tables->arena, row, block_word);
    if (target == 0) {
        return false;
    }
    memcpy(target, &mask, block_word);
    return true;
}
