#include <string.h>

#include "ctest/ctest.h"
#include "text/atlas/atlas.h"

enum {
    side = 128,
    small_side = 64,
    tall_side = 1024,
    texel_bytes = 4,
    table_count = 7,
    header_bytes = 12,
    record_bytes = 16,
    head_bytes = 54,
    hhea_bytes = 36,
    maxp_bytes = 6,
    cmap_bytes = 4,
    glyph_slot_count = 20,
    font_buffer_bytes = 2048,
    font_units_per_em = 1000,
    font_ascender = 800,
    font_descender = -200,
    font_advance_width = 500,
};

struct glyph_spec {
    int32_t width;
    int32_t height;
};

static int32_t glyph_tile_side(int32_t font_units) {
    int32_t scaled = font_units * text_atlas_em_texels + text_atlas_range_texels * font_units_per_em;
    return (scaled + font_units_per_em - 1) / font_units_per_em;
}

static struct text_atlas atlas;
static uint8_t texels[side * side * texel_bytes];
static uint8_t texels_copy[side * side * texel_bytes];
static uint8_t tall_texels[tall_side * tall_side * texel_bytes];
static uint8_t font_bytes[font_buffer_bytes];
static uint8_t saved_bytes[font_buffer_bytes];
static struct font_face face;
static struct font_face first_face;
static struct font_face second_face;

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

static bool build_font(const struct glyph_spec *specs, uint32_t count) {
    memset(font_bytes, 0, sizeof font_bytes);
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
    return font_open(&face, font_bytes, glyf_off + glyf_len);
}

static bool init_atlas_with_font(int32_t atlas_side, uint8_t *buffer, const struct glyph_spec *specs, uint32_t count) {
    if (!build_font(specs, count)) {
        return false;
    }
    if (!text_atlas_reset(&atlas, buffer, atlas_side)) {
        return false;
    }
    return text_atlas_add_face(&atlas, &face) == 0;
}

static uint32_t count_state(uint32_t state) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < text_atlas_glyph_capacity; i++) {
        if (atlas.glyphs[i].state == state) {
            total++;
        }
    }
    return total;
}

static bool areas_equal(struct render_area first, struct render_area second) {
    return first.left == second.left && first.top == second.top && first.width == second.width && first.height == second.height;
}

static void check_glyph_area(ctest_t *test, const struct text_atlas_glyph *glyph, struct render_area expected) {
    CHECK(test, areas_equal(glyph->texels, expected));
}

static bool is_opaque_black(const uint8_t *texel) {
    uint32_t packed = (uint32_t)texel[0] << 24 | (uint32_t)texel[1] << 16 | (uint32_t)texel[2] << 8 | (uint32_t)texel[3];
    return packed == 0x000000ffu;
}

static bool texel_is(const uint8_t *texel, uint32_t packed) {
    uint32_t value = (uint32_t)texel[0] << 24 | (uint32_t)texel[1] << 16 | (uint32_t)texel[2] << 8 | (uint32_t)texel[3];
    return value == packed;
}

static bool right_gutter_is_black(const struct text_atlas_glyph *glyph) {
    for (int32_t row = 0; row <= glyph->texels.height; row++) {
        const uint8_t *texel = texels + ((size_t)row * (size_t)small_side + (size_t)glyph->texels.width) * texel_bytes;
        if (!is_opaque_black(texel)) {
            return false;
        }
    }
    return true;
}

static bool bottom_gutter_is_black(const struct text_atlas_glyph *glyph) {
    for (int32_t column = 0; column <= glyph->texels.width; column++) {
        const uint8_t *texel = texels + ((size_t)glyph->texels.height * (size_t)small_side + (size_t)column) * texel_bytes;
        if (!is_opaque_black(texel)) {
            return false;
        }
    }
    return true;
}

static void reserve_cedes_the_bottom_rows(ctest_t *test) {
    CHECK(test, text_atlas_reset(&atlas, texels, side));
    CHECK_EQ_U64(test, (uint64_t)atlas.rows, side);
    struct render_area band = text_atlas_reserve(&atlas, 48);
    CHECK_EQ_U64(test, (uint64_t)band.top, 80);
    CHECK_EQ_U64(test, (uint64_t)band.height, 48);
    CHECK_EQ_U64(test, (uint64_t)band.width, side);
    CHECK_EQ_U64(test, (uint64_t)atlas.shelves[0].height, 80);
    CHECK_EQ_U64(test, atlas.shelf_count, 1);
}

static void reserve_keeps_room_for_glyphs(ctest_t *test) {
    CHECK(test, text_atlas_reset(&atlas, texels, side));
    struct render_area most = text_atlas_reserve(&atlas, 1000);
    CHECK_EQ_U64(test, (uint64_t)most.height, side - text_atlas_side_least);
    CHECK_EQ_U64(test, (uint64_t)atlas.rows, text_atlas_side_least);
    struct render_area none = text_atlas_reserve(&atlas, -5);
    CHECK_EQ_U64(test, (uint64_t)none.height, 0);
    CHECK_EQ_U64(test, (uint64_t)atlas.shelves[0].height, side);
}

static void reset_rejects_invalid_sides(ctest_t *test) {
    CHECK(test, !text_atlas_reset(&atlas, texels, 32));
    CHECK(test, !text_atlas_reset(&atlas, texels, 96));
    CHECK(test, !text_atlas_reset(&atlas, texels, 4096));
    CHECK(test, text_atlas_reset(&atlas, texels, small_side));
    CHECK(test, text_atlas_reset(&atlas, texels, side));
}

static void add_face_stops_at_capacity(ctest_t *test) {
    static const struct glyph_spec specs[1] = {{0, 0}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 1));
    for (uint32_t i = 1; i < text_atlas_face_capacity; i++) {
        CHECK_EQ_U64(test, text_atlas_add_face(&atlas, &face), i);
    }
    CHECK_EQ_U64(test, text_atlas_add_face(&atlas, &face), text_atlas_face_capacity);
    CHECK(test, text_atlas_lookup(&atlas, text_atlas_face_capacity, 0) == NULL);
}

static void shelves_fill_in_order(ctest_t *test) {
    static const struct glyph_spec specs[4] = {{400, 300}, {400, 300}, {400, 600}, {400, 300}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 4));
    for (uint32_t i = 0; i < 4; i++) {
        CHECK(test, text_atlas_lookup(&atlas, 0, i) != NULL);
    }
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 4), 4);
    const struct text_atlas_glyph *first = text_atlas_lookup(&atlas, 0, 0);
    const struct text_atlas_glyph *second = text_atlas_lookup(&atlas, 0, 1);
    const struct text_atlas_glyph *third = text_atlas_lookup(&atlas, 0, 2);
    const struct text_atlas_glyph *fourth = text_atlas_lookup(&atlas, 0, 3);
    check_glyph_area(test, first, (struct render_area){0, 0, glyph_tile_side(400), glyph_tile_side(300)});
    check_glyph_area(test, second, (struct render_area){18, 0, glyph_tile_side(400), glyph_tile_side(300)});
    check_glyph_area(test, third, (struct render_area){0, 16, glyph_tile_side(400), glyph_tile_side(600)});
    check_glyph_area(test, fourth, (struct render_area){36, 0, glyph_tile_side(400), glyph_tile_side(300)});
    CHECK_EQ_U64(test, fourth->shelf, 0);
    CHECK_EQ_U64(test, atlas.shelf_count, 3);
    CHECK_EQ_I64(test, atlas.shelves[1].top, 16);
    CHECK_EQ_I64(test, atlas.shelves[2].top, 48);
}

static void eviction_drops_least_recently_used_shelf(ctest_t *test) {
    static const struct glyph_spec specs[4] = {{1400, 400}, {1400, 400}, {1400, 100}, {1400, 400}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 4));
    const struct text_atlas_glyph *first = text_atlas_lookup(&atlas, 0, 0);
    const struct text_atlas_glyph *second = text_atlas_lookup(&atlas, 0, 1);
    const struct text_atlas_glyph *third = text_atlas_lookup(&atlas, 0, 2);
    CHECK(test, first != NULL && second != NULL && third != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 3), 3);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 2) != NULL);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 0) != NULL);
    text_atlas_next_frame(&atlas);
    CHECK_EQ_U64(test, atlas.shelves[0].used, 3);
    CHECK_EQ_U64(test, atlas.shelves[1].used, 1);
    CHECK_EQ_U64(test, atlas.shelves[2].used, 2);
    const struct text_atlas_glyph *fourth = text_atlas_lookup(&atlas, 0, 3);
    CHECK(test, fourth != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 4), 1);
    CHECK_EQ_U64(test, atlas.evictions, 1);
    CHECK_EQ_U64(test, atlas.refusals, 0);
    CHECK_EQ_U64(test, first->state, text_atlas_ready);
    CHECK_EQ_U64(test, second->state, text_atlas_free);
    CHECK_EQ_U64(test, third->state, text_atlas_ready);
    CHECK_EQ_U64(test, fourth->state, text_atlas_ready);
    CHECK_EQ_U64(test, fourth->shelf, 1);
    CHECK_EQ_U64(test, atlas.shelf_count, 3);
}

static void work_budget_is_never_exceeded(ctest_t *test) {
    static const struct glyph_spec specs[6] = {{200, 200}, {200, 200}, {200, 200}, {200, 200}, {200, 200}, {200, 200}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 6));
    for (uint32_t i = 0; i < 6; i++) {
        CHECK(test, text_atlas_lookup(&atlas, 0, i) != NULL);
    }
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 0), 0);
    CHECK_EQ_U64(test, count_state(text_atlas_ready), 0);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 2), 2);
    CHECK_EQ_U64(test, count_state(text_atlas_ready), 2);
    CHECK_EQ_U64(test, count_state(text_atlas_waiting), 4);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 3), 3);
    CHECK_EQ_U64(test, count_state(text_atlas_ready), 5);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 5), 1);
    CHECK_EQ_U64(test, count_state(text_atlas_ready), 6);
    CHECK_EQ_U64(test, count_state(text_atlas_waiting), 0);
}

static void full_atlas_refuses_without_overwriting(ctest_t *test) {
    static const struct glyph_spec specs[3] = {{1400, 800}, {1400, 600}, {1400, 800}};
    size_t buffer_bytes = small_side * small_side * texel_bytes;
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 3));
    CHECK(test, text_atlas_lookup(&atlas, 0, 0) != NULL);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 2), 2);
    struct render_area area_zero = text_atlas_lookup(&atlas, 0, 0)->texels;
    struct render_area area_one = text_atlas_lookup(&atlas, 0, 1)->texels;
    memcpy(texels_copy, texels, buffer_bytes);
    CHECK(test, text_atlas_lookup(&atlas, 0, 2) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 4), 0);
    CHECK_EQ_U64(test, atlas.evictions, 0);
    CHECK_EQ_U64(test, atlas.refusals, 1);
    CHECK_EQ_U64(test, text_atlas_lookup(&atlas, 0, 2)->state, text_atlas_waiting);
    CHECK(test, areas_equal(text_atlas_lookup(&atlas, 0, 0)->texels, area_zero));
    CHECK(test, areas_equal(text_atlas_lookup(&atlas, 0, 1)->texels, area_one));
    CHECK_EQ_MEM(test, texels, buffer_bytes, texels_copy, buffer_bytes);
}

static void same_glyph_on_two_faces_gets_two_tiles(ctest_t *test) {
    static const struct glyph_spec specs_first[1] = {{400, 300}};
    static const struct glyph_spec specs_second[1] = {{400, 600}};
    CHECK(test, build_font(specs_first, 1));
    memcpy(saved_bytes, font_bytes, font_buffer_bytes);
    first_face = face;
    first_face.bytes = saved_bytes;
    CHECK(test, build_font(specs_second, 1));
    second_face = face;
    CHECK(test, text_atlas_reset(&atlas, texels, small_side));
    CHECK_EQ_U64(test, text_atlas_add_face(&atlas, &first_face), 0);
    CHECK_EQ_U64(test, text_atlas_add_face(&atlas, &second_face), 1);
    const struct text_atlas_glyph *first = text_atlas_lookup(&atlas, 0, 0);
    const struct text_atlas_glyph *second = text_atlas_lookup(&atlas, 1, 0);
    CHECK(test, first != NULL);
    CHECK(test, second != NULL);
    CHECK(test, first != second);
    CHECK_EQ_U64(test, first->face, 0);
    CHECK_EQ_U64(test, second->face, 1);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 2), 2);
    check_glyph_area(test, first, (struct render_area){0, 0, glyph_tile_side(400), glyph_tile_side(300)});
    check_glyph_area(test, second, (struct render_area){0, 16, glyph_tile_side(400), glyph_tile_side(600)});
    CHECK_EQ_U64(test, first->state, text_atlas_ready);
    CHECK_EQ_U64(test, second->state, text_atlas_ready);
}

static void shelf_index_follows_split(ctest_t *test) {
    static const struct glyph_spec specs[4] = {{1400, 400}, {1400, 400}, {1400, 100}, {1400, 100}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 4));
    CHECK(test, text_atlas_lookup(&atlas, 0, 0) != NULL);
    const struct text_atlas_glyph *second = text_atlas_lookup(&atlas, 0, 1);
    const struct text_atlas_glyph *third = text_atlas_lookup(&atlas, 0, 2);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 3), 3);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    CHECK(test, text_atlas_lookup(&atlas, 0, 2) != NULL);
    const struct text_atlas_glyph *fourth = text_atlas_lookup(&atlas, 0, 3);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 4), 1);
    CHECK_EQ_U64(test, atlas.evictions, 1);
    CHECK_EQ_U64(test, atlas.shelf_count, 4);
    CHECK_EQ_U64(test, second->state, text_atlas_ready);
    CHECK_EQ_U64(test, second->shelf, 2);
    CHECK_EQ_U64(test, third->state, text_atlas_ready);
    CHECK_EQ_U64(test, third->shelf, 3);
    CHECK_EQ_U64(test, fourth->state, text_atlas_ready);
    CHECK_EQ_U64(test, fourth->shelf, 0);
    CHECK_EQ_I64(test, atlas.shelves[1].top, 16);
}

static void shelf_index_follows_merge(ctest_t *test) {
    static const struct glyph_spec specs[4] = {{1400, 400}, {1400, 400}, {1400, 100}, {1400, 1200}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 4));
    CHECK(test, text_atlas_lookup(&atlas, 0, 0) != NULL);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    const struct text_atlas_glyph *third = text_atlas_lookup(&atlas, 0, 2);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 3), 3);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 2) != NULL);
    const struct text_atlas_glyph *fourth = text_atlas_lookup(&atlas, 0, 3);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 4), 1);
    CHECK_EQ_U64(test, atlas.evictions, 2);
    CHECK_EQ_U64(test, atlas.shelf_count, 2);
    CHECK_EQ_U64(test, third->state, text_atlas_ready);
    CHECK_EQ_U64(test, third->shelf, 1);
    CHECK_EQ_U64(test, fourth->state, text_atlas_ready);
    check_glyph_area(test, fourth, (struct render_area){0, 0, glyph_tile_side(1400), glyph_tile_side(1200)});
}

static void evicted_glyph_leaves_no_texels_above_next_shelf(ctest_t *test) {
    static const struct glyph_spec specs[4] = {{1400, 843}, {1400, 400}, {1400, 300}, {1400, 300}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 4) && text_atlas_lookup(&atlas, 0, 0) != NULL && text_atlas_lookup(&atlas, 0, 1) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 2), 2);
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL && text_atlas_lookup(&atlas, 0, 2) != NULL && text_atlas_lookup(&atlas, 0, 3) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 2), 2);
    const uint8_t *above = &texels[(15 * small_side + 24) * texel_bytes];
    CHECK(test, atlas.glyphs[3].texels.top == 16 && atlas.glyphs[3].texels.left == 0 && (above[0] | above[1] | above[2]) == 0);
}

static bool is_empty(int32_t column, int32_t row) {
    const uint8_t *texel = &texels[(row * small_side + column) * texel_bytes];
    return (texel[0] | texel[1] | texel[2]) == 0;
}

static bool columns_unchanged(int32_t count) {
    for (int32_t row = 0; row < small_side; row++) {
        size_t offset = (size_t)(row * small_side) * texel_bytes;
        if (memcmp(&texels[offset], &texels_copy[offset], (size_t)count * texel_bytes) != 0) {
            return false;
        }
    }
    return true;
}

static void evicted_glyph_leaves_no_texels_left_of_neighbour(ctest_t *test) {
    static const struct glyph_spec specs[3] = {{1375, 1375}, {400, 187}, {400, 343}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 3) && text_atlas_lookup(&atlas, 0, 0) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 1), 1);
    CHECK(test, !is_empty(17, 12));
    text_atlas_next_frame(&atlas);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL && text_atlas_lookup(&atlas, 0, 2) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 1), 1);
    memcpy(texels_copy, texels, sizeof texels);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 1), 1);
    CHECK(test, atlas.upload.area.left + atlas.upload.area.width <= small_side && atlas.upload.area.top + atlas.upload.area.height <= small_side);
    CHECK(test, atlas.glyphs[2].texels.left == 18 && atlas.glyphs[2].texels.top == 0 && is_empty(17, 12) && columns_unchanged(17));
}

static void tile_over_the_limit_is_refused(ctest_t *test) {
    static const struct glyph_spec specs[2] = {{156, 7812}, {156, 7875}};
    CHECK(test, init_atlas_with_font(tall_side, tall_texels, specs, 2) && text_atlas_lookup(&atlas, 0, 0) != NULL && text_atlas_lookup(&atlas, 0, 1) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 2), 2);
    CHECK_EQ_U64(test, text_atlas_lookup(&atlas, 0, 0)->state, text_atlas_ready);
    CHECK_EQ_U64(test, text_atlas_lookup(&atlas, 0, 1)->state, text_atlas_failed);
}

static void tile_writes_texels_and_gutter(ctest_t *test) {
    static const struct glyph_spec specs[1] = {{400, 300}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 1));
    const struct text_atlas_glyph *glyph = text_atlas_lookup(&atlas, 0, 0);
    CHECK(test, glyph != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 1), 1);
    check_glyph_area(test, glyph, (struct render_area){0, 0, glyph_tile_side(400), glyph_tile_side(300)});
    const uint8_t *corner = texels;
    const uint8_t *inside = texels + (4 * small_side + 4) * texel_bytes;
    CHECK(test, texel_is(corner, 0x060620ffu));
    CHECK(test, texel_is(inside, 0xffffffffu));
    CHECK(test, right_gutter_is_black(glyph));
    CHECK(test, bottom_gutter_is_black(glyph));
    CHECK_EQ_U64(test, texels[(glyph->texels.height * small_side + glyph->texels.width + 1) * texel_bytes + 3], 0);
}

static void blank_and_oversized_glyphs(ctest_t *test) {
    static const struct glyph_spec specs[2] = {{0, 0}, {4000, 400}};
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 2));
    CHECK(test, text_atlas_lookup(&atlas, 0, 0) != NULL);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 2), 1);
    CHECK_EQ_U64(test, atlas.refusals, 1);
    CHECK_EQ_U64(test, text_atlas_lookup(&atlas, 0, 0)->state, text_atlas_blank);
    CHECK_EQ_U64(test, text_atlas_lookup(&atlas, 0, 1)->state, text_atlas_waiting);
    CHECK_EQ_I64(test, atlas.shelves[0].filled, 0);
}

static bool view_matches(const struct render_atlas *view, int32_t expected_side) {
    return view->texels == texels && view->width == (uint32_t)expected_side && view->height == (uint32_t)expected_side;
}

static void dirty_and_view_track_rendered_tiles(ctest_t *test) {
    static const struct glyph_spec specs[1] = {{400, 400}};
    struct render_area dirty;
    CHECK(test, init_atlas_with_font(small_side, texels, specs, 1));
    CHECK(test, text_atlas_take_dirty(&atlas, &dirty));
    CHECK_EQ_I64(test, dirty.width, small_side);
    CHECK(test, !text_atlas_take_dirty(&atlas, &dirty));
    CHECK(test, text_atlas_lookup(&atlas, 0, 0) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 1), 1);
    CHECK(test, text_atlas_take_dirty(&atlas, &dirty));
    CHECK(test, dirty.width > 0 && dirty.height > 0);
    struct render_atlas view = text_atlas_view(&atlas);
    CHECK(test, view_matches(&view, small_side));
}

static void null_texels_hands_over_upload(ctest_t *test) {
    static const struct glyph_spec specs[2] = {{400, 400}, {400, 400}};
    struct text_atlas_upload upload;
    CHECK(test, init_atlas_with_font(small_side, NULL, specs, 2));
    CHECK(test, text_atlas_lookup(&atlas, 0, 0) != NULL);
    CHECK(test, text_atlas_lookup(&atlas, 0, 1) != NULL);
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 4), 1);
    CHECK(test, text_atlas_take_upload(&atlas, &upload));
    CHECK(test, upload.texels != NULL && upload.area.width > 0 && upload.stride > 0);
    CHECK(test, !text_atlas_take_upload(&atlas, &upload));
    CHECK_EQ_U64(test, text_atlas_step(&atlas, 4), 1);
    CHECK(test, text_atlas_take_upload(&atlas, &upload));
}

static void slot_capacity_full_refuses_lookup(ctest_t *test) {
    static const struct glyph_spec specs[1] = {{100, 100}};
    CHECK(test, init_atlas_with_font(side, texels, specs, 1));
    for (uint32_t i = 0; i < text_atlas_glyph_capacity; i++) {
        CHECK(test, text_atlas_lookup(&atlas, 0, i) != NULL);
    }
    CHECK(test, text_atlas_lookup(&atlas, 0, text_atlas_glyph_capacity) == NULL);
    CHECK_EQ_U64(test, atlas.refusals, 1);
    CHECK_EQ_U64(test, count_state(text_atlas_waiting), text_atlas_glyph_capacity);
}

CTEST_SUITE("atlas",
            {"reserve_cedes_the_bottom_rows", reserve_cedes_the_bottom_rows},
            {"reserve_keeps_room_for_glyphs", reserve_keeps_room_for_glyphs},
            {"reset_rejects_invalid_sides", reset_rejects_invalid_sides},
            {"add_face_stops_at_capacity", add_face_stops_at_capacity},
            {"shelves_fill_in_order", shelves_fill_in_order},
            {"eviction_drops_least_recently_used_shelf", eviction_drops_least_recently_used_shelf},
            {"work_budget_is_never_exceeded", work_budget_is_never_exceeded},
            {"full_atlas_refuses_without_overwriting", full_atlas_refuses_without_overwriting},
            {"same_glyph_on_two_faces_gets_two_tiles", same_glyph_on_two_faces_gets_two_tiles},
            {"shelf_index_follows_split", shelf_index_follows_split},
            {"shelf_index_follows_merge", shelf_index_follows_merge},
            {"evicted_glyph_leaves_no_texels_above_next_shelf", evicted_glyph_leaves_no_texels_above_next_shelf},
            {"evicted_glyph_leaves_no_texels_left_of_neighbour", evicted_glyph_leaves_no_texels_left_of_neighbour},
            {"tile_over_the_limit_is_refused", tile_over_the_limit_is_refused},
            {"tile_writes_texels_and_gutter", tile_writes_texels_and_gutter},
            {"blank_and_oversized_glyphs", blank_and_oversized_glyphs},
            {"dirty_and_view_track_rendered_tiles", dirty_and_view_track_rendered_tiles},
            {"null_texels_hands_over_upload", null_texels_hands_over_upload},
            {"slot_capacity_full_refuses_lookup", slot_capacity_full_refuses_lookup})
