#ifndef JUI_CORE_TABLES_SRC_BLOCK_H
#define JUI_CORE_TABLES_SRC_BLOCK_H

#include "core/tables/tables.h"

enum {
    block_word = sizeof(uint32_t),
    flag_dirty = 1,
    flag_bound = 2,
    flag_unindexed = 16
};

__attribute__((warn_unused_result)) uint32_t block_word_at(const uint8_t *bytes);
__attribute__((warn_unused_result)) JuiBytes block_field(JuiBytes block, uint32_t field);
__attribute__((warn_unused_result)) bool block_replace(JuiTables *tables, uint32_t row, uint32_t field, JuiBytes bytes);
__attribute__((warn_unused_result)) bool block_clear(JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) uint32_t block_empty_bytes(void);
__attribute__((warn_unused_result)) uint32_t block_replaced_length(const JuiTables *tables, uint32_t row, uint32_t field, uint32_t length);
void tables_give_row(JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) bool block_is_row(const JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) JuiBytes block_of(const JuiTables *tables, uint32_t row);

void bind_remove_row(JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) bool bind_step_hash(JuiBytes path, uint32_t *offset, uint32_t *hash);
__attribute__((warn_unused_result)) bool bind_update_row(JuiTables *tables, uint32_t row);

#endif
