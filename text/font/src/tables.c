#include "text/font/font.h"

enum {
    byte_bits = 8,
    word_bytes = 2,
    long_bytes = 4,
    table_count_at = 4,
    table_records_at = 12,
    table_record_bytes = 16,
    table_offset_at = 8,
    units_per_em_at = 18,
    location_format_at = 50,
    glyph_count_at = 4,
    metric_count_at = 34,
    ascender_at = 4,
    descender_at = 6,
    line_gap_at = 8,
    head_bytes = 54,
    horizontal_header_bytes = 36,
    profile_bytes = 6,
};

static const uint32_t sign_bit = 0x8000u;
static const int32_t word_span = 0x10000;
static const uint32_t tag_cmap = 0x636d6170u;
static const uint32_t tag_glyf = 0x676c7966u;
static const uint32_t tag_loca = 0x6c6f6361u;
static const uint32_t tag_hmtx = 0x686d7478u;
static const uint32_t tag_gpos = 0x47504f53u;
static const uint32_t tag_head = 0x68656164u;
static const uint32_t tag_hhea = 0x68686561u;
static const uint32_t tag_maxp = 0x6d617870u;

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

static uint32_t find_table(const struct font_face *face, uint32_t tag, uint32_t least_bytes) {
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

static bool read_header_tables(struct font_face *face) {
    uint32_t head = find_table(face, tag_head, head_bytes);
    uint32_t horizontal = find_table(face, tag_hhea, horizontal_header_bytes);
    uint32_t profile = find_table(face, tag_maxp, profile_bytes);
    if (head == 0 || horizontal == 0 || profile == 0) {
        return false;
    }
    face->units_per_em = font_read16(face, head + units_per_em_at);
    face->long_locations = font_read16(face, head + location_format_at) != 0;
    face->glyph_count = font_read16(face, profile + glyph_count_at);
    face->metric_count = font_read16(face, horizontal + metric_count_at);
    face->ascender = font_signed16(face, horizontal + ascender_at);
    face->descender = font_signed16(face, horizontal + descender_at);
    face->line_gap = font_signed16(face, horizontal + line_gap_at);
    return face->units_per_em != 0 && face->metric_count != 0;
}

bool font_open(struct font_face *face, const uint8_t *bytes, uint32_t size) {
    *face = (struct font_face){.bytes = bytes, .size = size};
    if (!read_header_tables(face)) {
        return false;
    }
    face->character_map = find_table(face, tag_cmap, long_bytes);
    face->glyph_data = find_table(face, tag_glyf, 0);
    face->glyph_locations = find_table(face, tag_loca, 0);
    face->horizontal_metrics = find_table(face, tag_hmtx, long_bytes);
    face->positioning = find_table(face, tag_gpos, table_records_at - long_bytes);
    return face->character_map != 0 && face->glyph_data != 0 && face->glyph_locations != 0 && face->horizontal_metrics != 0;
}

int32_t font_advance(const struct font_face *face, uint32_t glyph) {
    uint32_t metric = glyph < face->metric_count ? glyph : face->metric_count - 1;
    return (int32_t)font_read16(face, face->horizontal_metrics + metric * long_bytes);
}
