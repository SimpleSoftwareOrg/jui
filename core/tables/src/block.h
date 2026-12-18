#ifndef JUI_CORE_TABLES_SRC_BLOCK_H
#define JUI_CORE_TABLES_SRC_BLOCK_H

#include "core/tables/tables.h"

enum {
    block_field_children = sdk_slot_count,
    block_field_id = sdk_slot_count + 1,
    block_word = sizeof(uint32_t)
};

uint32_t block_read_word(const uint8_t *bytes);
JuiBytes block_span(JuiBytes block, uint32_t *offset);
JuiBytes block_field(JuiBytes block, uint32_t field);
bool block_write(JuiTables *tables, uint32_t row, const JuiComponent *component);
uint32_t block_hash(uint32_t surface, JuiBytes identifier);

#endif
