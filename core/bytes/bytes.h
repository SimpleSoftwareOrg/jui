#ifndef JUI_CORE_BYTES_BYTES_H
#define JUI_CORE_BYTES_BYTES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} JuiBytes;

__attribute__((warn_unused_result)) JuiBytes jui_bytes_of(const char *word);
__attribute__((warn_unused_result)) bool jui_bytes_is_raw(const uint8_t *bytes, uint32_t length, const char *word);
__attribute__((warn_unused_result)) uint32_t jui_bytes_among_raw(const uint8_t *bytes, uint32_t length, const char *const *words,
                                                                 uint32_t count);

__attribute__((warn_unused_result)) uint32_t jui_bytes_points_raw(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint32_t jui_bytes_points_before_raw(const uint8_t *bytes, uint32_t length, uint32_t end);
__attribute__((warn_unused_result)) uint32_t jui_bytes_point_at_raw(const uint8_t *bytes, uint32_t length, uint32_t index);

__attribute__((warn_unused_result)) uint32_t jui_bytes_hash_raw(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint64_t jui_bytes_mix_raw(uint64_t hash, const uint8_t *bytes, uint32_t length);

__attribute__((warn_unused_result)) static inline bool jui_bytes_is(JuiBytes text, const char *word) {
    return jui_bytes_is_raw(text.bytes, text.length, word);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_bytes_among(JuiBytes text, const char *const *words, uint32_t count) {
    return jui_bytes_among_raw(text.bytes, text.length, words, count);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_bytes_points(JuiBytes text) {
    return jui_bytes_points_raw(text.bytes, text.length);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_bytes_points_before(JuiBytes text, uint32_t end) {
    return jui_bytes_points_before_raw(text.bytes, text.length, end);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_bytes_point_at(JuiBytes text, uint32_t index) {
    return jui_bytes_point_at_raw(text.bytes, text.length, index);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_bytes_hash(JuiBytes bytes) {
    return jui_bytes_hash_raw(bytes.bytes, bytes.length);
}

__attribute__((warn_unused_result)) static inline uint64_t jui_bytes_mix(uint64_t hash, JuiBytes bytes) {
    return jui_bytes_mix_raw(hash, bytes.bytes, bytes.length);
}

#endif
