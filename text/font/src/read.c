#include "internal.h"

enum {
    byte_bits = 8,
    word_bytes = 2,
    long_bytes = 4,
    table_count_at = 4,
    table_records_at = 12,
    table_record_bytes = 16,
    table_offset_at = 8
};

static const uint32_t sign_bit = 0x8000u;
static const int32_t word_span = 0x10000;

__attribute__((noinline)) uint32_t font_read16(const struct font_face *face, uint32_t offset) {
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

uint32_t font_table(const struct font_face *face, uint32_t tag, uint32_t least_bytes) {
    uint32_t count = font_read16(face, table_count_at);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t record = table_records_at + index * table_record_bytes;
        if (font_read32(face, record) == tag) {
            uint32_t offset = font_read32(face, record + table_offset_at);
            uint32_t length = font_read32(face, record + table_offset_at + long_bytes);
            bool fits = offset <= face->size && length <= face->size - offset && length >= least_bytes;
            return fits ? offset : 0;
        }
    }
    return 0;
}

uint32_t font_glyph_location(const struct font_face *face, uint32_t glyph) {
    if (face->long_locations) {
        return font_read32(face, face->glyph_locations + glyph * long_bytes);
    }
    return font_read16(face, face->glyph_locations + glyph * word_bytes) * word_bytes;
}
