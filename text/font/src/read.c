#include "text/font/font.h"

enum {
    byte_bits = 8,
    word_bytes = 2,
    long_bytes = 4
};

static const uint32_t sign_bit = 0x8000u;
static const int32_t word_span = 0x10000;

uint32_t font_read16(const struct font_face *face, uint32_t offset) {
    if (offset > face->size || face->size - offset < word_bytes) {
        return 0;
    }
    return (uint32_t)face->bytes[offset] << byte_bits | face->bytes[offset + 1];
}

uint32_t font_read32(const struct font_face *face, uint32_t offset) {
    if (offset > face->size || face->size - offset < long_bytes) {
        return 0;
    }
    return font_read16(face, offset) << (byte_bits * word_bytes) | font_read16(face, offset + word_bytes);
}

int32_t font_signed16(const struct font_face *face, uint32_t offset) {
    uint32_t value = font_read16(face, offset);
    return (value & sign_bit) != 0 ? (int32_t)value - word_span : (int32_t)value;
}
