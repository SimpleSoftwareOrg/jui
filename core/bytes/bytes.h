#ifndef JUI_CORE_BYTES_BYTES_H
#define JUI_CORE_BYTES_BYTES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} JuiBytes;

JuiBytes jui_bytes_of(const char *word);
bool jui_bytes_is(JuiBytes text, const char *word);
uint32_t jui_bytes_among(JuiBytes text, const char *const *words, uint32_t count);

uint32_t jui_bytes_points(JuiBytes text);
uint32_t jui_bytes_points_before(JuiBytes text, uint32_t end);
uint32_t jui_bytes_point_at(JuiBytes text, uint32_t index);

uint32_t jui_bytes_hash(JuiBytes bytes);
uint64_t jui_bytes_mix(uint64_t hash, JuiBytes bytes);

#endif
