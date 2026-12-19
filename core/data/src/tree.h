#ifndef JUI_CORE_DATA_SRC_TREE_H
#define JUI_CORE_DATA_SRC_TREE_H

#include "core/data/data.h"

uint32_t tree_alloc(JuiData *data, JuiKind kind);
void tree_free(JuiData *data, uint32_t node);
void tree_unlink(JuiData *data, uint32_t node);
void tree_insert(JuiData *data, uint32_t parent, uint32_t child);
void tree_replace(JuiData *data, uint32_t old, uint32_t fresh);
bool tree_set_key(JuiData *data, uint32_t node, JuiBytes key);
bool tree_set_text(JuiData *data, uint32_t node, JuiBytes text);
uint32_t tree_member(const JuiData *data, uint32_t object, JuiBytes key);
uint32_t tree_element(const JuiData *data, uint32_t array, uint32_t index);
bool tree_bytes_equal(JuiBytes left, JuiBytes right);
uint32_t tree_build(JuiData *data, JuiBytes value, JuiDataStatus *status);
uint32_t tree_step(const JuiData *data, uint32_t node, JuiBytes segment);
uint32_t tree_index_limit(const JuiData *data, uint32_t array);
bool tree_same_scalar(const JuiData *data, uint32_t left, uint32_t right);

#endif
