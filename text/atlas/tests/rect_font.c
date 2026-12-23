#include <string.h>

#include "rect_font.h"

enum {
    table_count = 7,
    header_bytes = 12,
    record_bytes = 16,
    head_bytes = 54,
    hhea_bytes = 36,
    maxp_bytes = 6,
    cmap_bytes = 4,
    font_ascender = 800,
    font_descender = -200,
    font_advance_width = 500,
};

static uint8_t *font_bytes;

static void put16(uint8_t *buf, uint32_t offset, uint32_t value) {
    buf[offset] = (uint8_t)((value >> 8) & 0xffu);
    buf[offset + 1] = (uint8_t)(value & 0xffu);
}

static void put32(uint8_t *buf, uint32_t offset, uint32_t value) {
    put16(buf, offset, (value >> 16) & 0xffffu);
    put16(buf, offset + 2, value & 0xffffu);
}

static void put_record(uint32_t index, uint32_t tag, uint32_t offset, uint32_t length) {
    uint32_t base = header_bytes + index * record_bytes;
    put32(font_bytes, base, tag);
    put32(font_bytes, base + 4, 0);
    put32(font_bytes, base + 8, offset);
    put32(font_bytes, base + 12, length);
}

static uint32_t write_rect_glyph(uint32_t offset, int32_t width, int32_t height) {
    uint32_t pos = offset;
    put16(font_bytes, pos, 1);
    put16(font_bytes, pos + 2, 0);
    put16(font_bytes, pos + 4, 0);
    put16(font_bytes, pos + 6, (uint32_t)width);
    put16(font_bytes, pos + 8, (uint32_t)height);
    pos += 10;
    put16(font_bytes, pos, 3);
    put16(font_bytes, pos + 2, 0);
    pos += 4;
    for (uint32_t i = 0; i < 4; i++) {
        font_bytes[pos + i] = 1;
    }
    pos += 4;
    put16(font_bytes, pos, 0);
    put16(font_bytes, pos + 2, (uint32_t)width);
    put16(font_bytes, pos + 4, 0);
    put16(font_bytes, pos + 6, (uint32_t)(-width));
    pos += 8;
    put16(font_bytes, pos, 0);
    put16(font_bytes, pos + 2, 0);
    put16(font_bytes, pos + 4, (uint32_t)height);
    put16(font_bytes, pos + 6, 0);
    pos += 8;
    return pos - offset;
}

static uint32_t write_glyf_data(uint32_t glyf_off, uint32_t loca_off, const struct glyph_spec *specs, uint32_t count) {
    uint32_t cursor = 0;
    for (uint32_t i = 0; i < count; i++) {
        put32(font_bytes, loca_off + i * 4, cursor);
        if (specs[i].width > 0 && specs[i].height > 0) {
            cursor += write_rect_glyph(glyf_off + cursor, specs[i].width, specs[i].height);
        }
    }
    put32(font_bytes, loca_off + count * 4, cursor);
    return cursor;
}

static void put_directory(uint32_t head_off, uint32_t glyf_off, uint32_t glyf_len, uint32_t count) {
    uint32_t hhea_off = head_off + head_bytes;
    uint32_t maxp_off = hhea_off + hhea_bytes;
    uint32_t cmap_off = maxp_off + maxp_bytes;
    uint32_t hmtx_off = cmap_off + cmap_bytes;
    uint32_t loca_off = hmtx_off + count * 4;
    put_record(0, 0x636d6170u, cmap_off, cmap_bytes);
    put_record(1, 0x676c7966u, glyf_off, glyf_len);
    put_record(2, 0x68656164u, head_off, head_bytes);
    put_record(3, 0x68686561u, hhea_off, hhea_bytes);
    put_record(4, 0x686d7478u, hmtx_off, count * 4);
    put_record(5, 0x6c6f6361u, loca_off, (count + 1) * 4);
    put_record(6, 0x6d617870u, maxp_off, maxp_bytes);
}

bool rect_font_open(struct font_face *face, uint8_t *bytes, const struct glyph_spec *specs, uint32_t count) {
    font_bytes = bytes;
    memset(font_bytes, 0, rect_font_buffer_bytes);
    uint32_t head_off = header_bytes + table_count * record_bytes;
    uint32_t hhea_off = head_off + head_bytes;
    uint32_t maxp_off = hhea_off + hhea_bytes;
    uint32_t hmtx_off = maxp_off + maxp_bytes + cmap_bytes;
    uint32_t loca_off = hmtx_off + count * 4;
    uint32_t glyf_off = loca_off + (count + 1) * 4;
    uint32_t glyf_len = write_glyf_data(glyf_off, loca_off, specs, count);
    put32(font_bytes, 0, 0x00010000u);
    put16(font_bytes, 4, table_count);
    put16(font_bytes, head_off + 18, font_units_per_em);
    put16(font_bytes, head_off + 50, 1);
    put16(font_bytes, hhea_off + 4, (uint32_t)font_ascender);
    put16(font_bytes, hhea_off + 6, (uint32_t)font_descender);
    put16(font_bytes, hhea_off + 34, count);
    put16(font_bytes, maxp_off + 4, count);
    for (uint32_t i = 0; i < count; i++) {
        put16(font_bytes, hmtx_off + i * 4, font_advance_width);
    }
    put_directory(head_off, glyf_off, glyf_len, count);
    return font_open(face, font_bytes, glyf_off + glyf_len);
}
