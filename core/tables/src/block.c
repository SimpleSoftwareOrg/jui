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
    uint32_t mask = block.length >= block_word ? block_word_at(block.bytes) : 0;
    uint32_t offset = block_word;
    if (field >= jui_field_count || (mask >> field & 1) == 0) {
        return (JuiBytes){0, 0};
    }
    for (uint32_t i = 0; i < field; i++) {
        if ((mask >> i & 1) != 0) {
            (void)next_span(block, &offset);
        }
    }
    return next_span(block, &offset);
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

enum {
    block_empty_length = block_word
};

uint32_t block_empty_bytes(void) {
    return block_empty_length;
}

uint32_t block_replaced_length(const JuiTables *tables, uint32_t row, uint32_t field, uint32_t length) {
    uint32_t current = jui_arena_length(&tables->arena, row);
    uint32_t base = current > 0 ? current : block_word;
    uint32_t old_len = block_field(block_of(tables, row), field).length;
    uint32_t old_part = old_len > 0 ? block_word + old_len : 0;
    uint32_t new_part = length > 0 ? block_word + length : 0;
    uint32_t kept = base >= old_part ? base - old_part : 0;
    if (length > jui_row_block_cap || new_part > jui_row_block_cap - kept) {
        return jui_row_block_cap + 1;
    }
    return kept + new_part;
}

bool block_clear(JuiTables *tables, uint32_t row) {
    uint32_t mask = 0;
    uint8_t *target = jui_arena_reserve(&tables->arena, row, block_empty_length);
    if (target == 0) {
        return false;
    }
    memcpy(target, &mask, block_empty_length);
    return true;
}
