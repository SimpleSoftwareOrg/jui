#ifndef JUI_CORE_DATA_SRC_TREE_H
#define JUI_CORE_DATA_SRC_TREE_H

#include "core/data/data.h"

uint32_t tree_alloc(JuiData *data, JuiKind kind);
void tree_free(JuiData *data, uint32_t node);
void tree_unlink(JuiData *data, uint32_t node);
void tree_insert(JuiData *data, uint32_t parent, uint32_t child);
void tree_replace(JuiData *data, uint32_t old, uint32_t fresh);
bool tree_set_key_raw(JuiData *data, uint32_t node, const uint8_t *bytes, uint32_t length);
bool tree_set_text_raw(JuiData *data, uint32_t node, const uint8_t *bytes, uint32_t length);
uint32_t tree_member_raw(const JuiData *data, uint32_t object, const uint8_t *bytes, uint32_t length);
uint32_t tree_element(const JuiData *data, uint32_t array, uint32_t index);
bool tree_bytes_equal_raw(const uint8_t *left_bytes, uint32_t left_length, const uint8_t *right_bytes, uint32_t right_length);
uint32_t tree_step_raw(const JuiData *data, uint32_t node, const uint8_t *bytes, uint32_t length);
uint32_t tree_index_limit(const JuiData *data, uint32_t array);
bool tree_same_scalar(const JuiData *data, uint32_t left, uint32_t right);

static inline bool tree_set_key(JuiData *data, uint32_t node, JuiBytes key) {
    return tree_set_key_raw(data, node, key.bytes, key.length);
}

static inline bool tree_set_text(JuiData *data, uint32_t node, JuiBytes text) {
    return tree_set_text_raw(data, node, text.bytes, text.length);
}

static inline uint32_t tree_member(const JuiData *data, uint32_t object, JuiBytes key) {
    return tree_member_raw(data, object, key.bytes, key.length);
}

static inline bool tree_bytes_equal(JuiBytes left, JuiBytes right) {
    return tree_bytes_equal_raw(left.bytes, left.length, right.bytes, right.length);
}

static inline uint32_t tree_step(const JuiData *data, uint32_t node, JuiBytes segment) {
    return tree_step_raw(data, node, segment.bytes, segment.length);
}

#endif
