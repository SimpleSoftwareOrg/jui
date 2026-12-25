#ifndef JUI_CORE_DATA_SRC_PATH_H
#define JUI_CORE_DATA_SRC_PATH_H

#include "core/data/data.h"

bool path_next_raw(const uint8_t *bytes, uint32_t length, uint32_t *offset, JuiBytes *segment);
bool path_is_key_raw(const uint8_t *seg_bytes, uint32_t seg_length, const uint8_t *key_bytes, uint32_t key_length);
bool path_index_raw(const uint8_t *bytes, uint32_t length, uint32_t *index);
bool path_index_below_raw(const uint8_t *bytes, uint32_t length, uint32_t *index, uint32_t limit);
bool path_forbidden_raw(const uint8_t *bytes, uint32_t length);
bool path_decode(JuiBytes segment, uint8_t *out, uint32_t capacity, uint32_t *length);

static inline bool path_next(JuiBytes path, uint32_t *offset, JuiBytes *segment) {
    return path_next_raw(path.bytes, path.length, offset, segment);
}

static inline bool path_is_key(JuiBytes segment, JuiBytes key) {
    return path_is_key_raw(segment.bytes, segment.length, key.bytes, key.length);
}

static inline bool path_index(JuiBytes segment, uint32_t *index) {
    return path_index_raw(segment.bytes, segment.length, index);
}

static inline bool path_index_below(JuiBytes segment, uint32_t *index, uint32_t limit) {
    return path_index_below_raw(segment.bytes, segment.length, index, limit);
}

static inline bool path_forbidden(JuiBytes segment) {
    return path_forbidden_raw(segment.bytes, segment.length);
}

#endif
