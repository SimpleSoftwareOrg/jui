#include "ctest/ctest.h"
#include "text/font/font.h"

enum {
    glyph_simple = 0,
    glyph_comp_byte = 1,
    glyph_comp_word = 2,
    glyph_comp_scale = 3,
    glyph_truncated = 4,
    glyph_count = 5,
    loc_table_at = 0,
    glyf_table_at = 12,
    gpos_start = 2,
    gpos_pair_pos_1 = -50,
    gpos_pair_pos_2 = 25,
    gpos_class_1 = -80,
    gpos_class_2 = 40,
    simple_dx = 10,
    simple_dy = 20,
    simple_p1_x = 7,
    simple_p1_y = 15,
    simple_p2_y = -285,
    comp_byte_x = -5,
    comp_byte_y = 12,
    comp_word_x = -300,
    comp_word_y = 400,
    gpos_glyph_a = 1,
    gpos_glyph_b = 2,
    gpos_glyph_c = 3,
    gpos_glyph_d = 4,
    gpos_miss = 99,
    gpos_class_l1 = 10,
    gpos_class_l2 = 11,
    gpos_class_r1 = 20,
    gpos_class_r2 = 21,
    gpos_class_rmiss = 25,
    expected_points = 3
};

static const uint8_t outline_bytes[] = {
    0, 0, 0, 12, 0, 20, 0, 29, 0, 37, 0, 43,
    0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 2, 0, 0, 0x37, 0x06, 0x11, 10, 3, 20, 5, 0xFE, 0xD4, 0,
    0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0x02, 0, 0, 0xFB, 12,
    0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0x03, 0, 0, 0xFE, 0xD4, 0x01, 0x90,
    0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0x0A, 0, 0, 0, 0,
    0, 2, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 2,
};

static const uint8_t gpos_bytes[] = {
    0, 0,
    0, 1, 0, 0, 0, 0, 0, 0, 0, 10,
    0, 2, 0, 6, 0, 48,
    0, 2, 0, 0, 0, 1, 0, 8,
    0, 1, 0, 26, 0, 4, 0, 0, 0, 2, 0, 14, 0, 20,
    0, 1, 0, 2, 0xFF, 0xCE,
    0, 1, 0, 4, 0, 25,
    0, 1, 0, 2, 0, 1, 0, 3,
    0, 2, 0, 0, 0, 1, 0, 8,
    0, 2, 0, 28, 0, 4, 0, 0, 0, 38, 0, 50, 0, 3, 0, 2,
    0, 0, 0, 0, 0, 0, 0xFF, 0xB0, 0, 0, 0, 40,
    0, 2, 0, 1, 0, 10, 0, 12, 0, 0,
    0, 1, 0, 10, 0, 3, 0, 1, 0, 2, 0, 1,
    0, 2, 0, 1, 0, 20, 0, 22, 0, 1,
};

static struct font_outline outline;

static void simple_and_composite_outlines(ctest_t *test) {
    struct font_face face = {0};
    face.bytes = outline_bytes;
    face.size = sizeof outline_bytes;
    face.glyph_locations = loc_table_at;
    face.glyph_data = glyf_table_at;
    face.glyph_count = glyph_count;
    CHECK(test, font_read_outline(&face, glyph_simple, &outline));
    CHECK_EQ_U64(test, outline.point_count, expected_points);
    CHECK_EQ_I64(test, outline.columns[0], simple_dx);
    CHECK_EQ_I64(test, outline.rows[0], simple_dy);
    CHECK_EQ_I64(test, outline.columns[1], simple_p1_x);
    CHECK_EQ_I64(test, outline.rows[1], simple_p1_y);
    CHECK_EQ_I64(test, outline.columns[expected_points - 1], simple_p1_x);
    CHECK_EQ_I64(test, outline.rows[expected_points - 1], simple_p2_y);
    CHECK(test, font_read_outline(&face, glyph_comp_byte, &outline));
    CHECK_EQ_I64(test, outline.columns[0], simple_dx + comp_byte_x);
    CHECK_EQ_I64(test, outline.rows[0], simple_dy + comp_byte_y);
    CHECK(test, font_read_outline(&face, glyph_comp_word, &outline));
    CHECK_EQ_I64(test, outline.columns[0], simple_dx + comp_word_x);
    CHECK_EQ_I64(test, outline.rows[0], simple_dy + comp_word_y);
    CHECK(test, !font_read_outline(&face, glyph_comp_scale, &outline));
    CHECK(test, !font_read_outline(&face, glyph_truncated, &outline));
}

static void kerning_reads_pair_formats(ctest_t *test) {
    static struct font_face empty;
    empty.bytes = gpos_bytes;
    empty.size = sizeof gpos_bytes;
    CHECK_EQ_I64(test, font_kerning(&empty, gpos_glyph_a, gpos_glyph_b), 0);
    static struct font_face face;
    face = empty;
    face.positioning = gpos_start;
    CHECK_EQ_I64(test, font_kerning(&face, gpos_glyph_a, gpos_glyph_b), gpos_pair_pos_1);
    CHECK_EQ_I64(test, font_kerning(&face, gpos_glyph_c, gpos_glyph_d), gpos_pair_pos_2);
    CHECK_EQ_I64(test, font_kerning(&face, gpos_glyph_a, gpos_miss), 0);
    CHECK_EQ_I64(test, font_kerning(&face, gpos_class_l1, gpos_class_r2), gpos_class_1);
    CHECK_EQ_I64(test, font_kerning(&face, gpos_class_l2, gpos_class_r1), gpos_class_2);
    CHECK_EQ_I64(test, font_kerning(&face, gpos_class_l1, gpos_class_rmiss), 0);
}

CTEST_SUITE("font",
            { "simple_and_composite_outlines", simple_and_composite_outlines },
            { "kerning_reads_pair_formats", kerning_reads_pair_formats })
