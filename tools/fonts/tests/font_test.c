#include <string.h>

#include "ctest/ctest.h"
#include "tools/fonts/chunks/noto_mono_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_mono_regular_latin.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"
#include "text/font/font.h"

enum {
    font_room = 65536,
    zhe = 0x0416,
    after_the_letters = 0x3000
};

static struct font_face face;
static uint8_t own_font[font_room];
static struct font_outline outline;

static bool open_embedded(const unsigned char *bytes, size_t size) {
    return font_open(&face, bytes, (uint32_t)size);
}

static void opens_a_chunk_and_reads_its_header(ctest_t *test) {
    CHECK(test, open_embedded(noto_regular_latin, noto_regular_latin_len));
    CHECK_EQ_U64(test, face.units_per_em, 1000);
    CHECK(test, face.glyph_count > 300 && face.positioning != 0);
}

static void refuses_a_truncated_font(ctest_t *test) {
    CHECK(test, !open_embedded(noto_regular_latin, 40));
    CHECK(test, !open_embedded(noto_regular_latin, 0));
}

static void maps_codepoints_to_glyphs(ctest_t *test) {
    CHECK(test, open_embedded(noto_regular_latin, noto_regular_latin_len));
    uint32_t letter = font_glyph(&face, 'A');
    CHECK(test, letter != 0 && letter != font_glyph(&face, 'B'));
    CHECK(test, font_glyph(&face, 0x20AC) != 0);
    CHECK_EQ_U64(test, font_glyph(&face, 0x0416), 0);
    CHECK_EQ_U64(test, font_glyph(&face, 0x1F600), 0);
    CHECK(test, open_embedded(noto_regular_cyrillic, noto_regular_cyrillic_len));
    CHECK(test, font_glyph(&face, 0x0416) != 0);
}

static bool open_in_one_place(const unsigned char *bytes, size_t size) {
    memset(own_font, 0, sizeof own_font);
    memcpy(own_font, bytes, size);
    return font_open(&face, own_font, font_room);
}

static void a_replaced_font_answers_with_its_own_letters(ctest_t *test) {
    CHECK(test, open_in_one_place(noto_regular_latin, noto_regular_latin_len));
    CHECK_EQ_U64(test, font_glyph(&face, zhe), 0);
    CHECK(test, font_glyph(&face, 'A') != 0);
    CHECK(test, open_in_one_place(noto_regular_cyrillic, noto_regular_cyrillic_len));
    CHECK(test, font_glyph(&face, zhe) != 0);
    CHECK_EQ_U64(test, font_glyph(&face, 'A'), 0);
}

static void letters_in_one_place_keep_their_own_glyph(ctest_t *test) {
    CHECK(test, open_embedded(noto_regular_latin, noto_regular_latin_len));
    struct font_face other = face;
    uint32_t wrong = 0;
    for (uint32_t letter = 0; letter < after_the_letters; letter++) {
        uint32_t first = font_glyph(&face, letter);
        wrong += font_glyph(&other, letter) != first || font_glyph(&face, letter) != first ? 1 : 0;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void two_open_fonts_keep_their_own_letters(ctest_t *test) {
    struct font_face latin;
    struct font_face cyrillic;
    CHECK(test, font_open(&latin, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    CHECK(test, font_open(&cyrillic, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    for (uint32_t round = 0; round < 2; round++) {
        CHECK(test, font_glyph(&latin, 'A') != 0);
        CHECK(test, font_glyph(&cyrillic, 0x0416) != 0);
        CHECK_EQ_U64(test, font_glyph(&latin, 0x0416), 0);
        CHECK_EQ_U64(test, font_glyph(&cyrillic, 'A'), 0);
    }
}

static void reads_advances_and_kerning(ctest_t *test) {
    CHECK(test, open_embedded(roboto_regular_latin, roboto_regular_latin_len));
    uint32_t letter_a = font_glyph(&face, 'A');
    uint32_t letter_v = font_glyph(&face, 'V');
    CHECK(test, font_advance(&face, letter_a) > 0);
    CHECK(test, font_advance(&face, font_glyph(&face, 'i')) < font_advance(&face, font_glyph(&face, 'm')));
    CHECK(test, font_kerning(&face, letter_a, letter_v) < 0);
    CHECK_EQ_U64(test, (uint64_t)font_kerning(&face, font_glyph(&face, 'o'), font_glyph(&face, 'o')), 0);
}

static void reads_outlines(ctest_t *test) {
    CHECK(test, open_embedded(noto_regular_latin, noto_regular_latin_len));
    CHECK(test, font_read_outline(&face, font_glyph(&face, 'o'), &outline));
    CHECK_EQ_U64(test, outline.contour_count, 2);
    CHECK(test, font_read_outline(&face, font_glyph(&face, ' '), &outline));
    CHECK_EQ_U64(test, outline.point_count, 0);
    CHECK(test, font_read_outline(&face, font_glyph(&face, 0x00C5), &outline));
    CHECK(test, outline.contour_count >= 3);
    CHECK(test, font_read_outline(&face, face.glyph_count + 5, &outline));
    CHECK_EQ_U64(test, outline.point_count, 0);
}

static void mono_chunks_have_one_advance(ctest_t *test) {
    CHECK(test, open_embedded(noto_mono_regular_latin, noto_mono_regular_latin_len));
    int32_t advance = font_advance(&face, font_glyph(&face, 'i'));
    CHECK(test, advance > 0);
    CHECK_EQ_U64(test, (uint64_t)font_advance(&face, font_glyph(&face, 'W')), (uint64_t)advance);
    CHECK_EQ_U64(test, (uint64_t)font_advance(&face, font_glyph(&face, ' ')), (uint64_t)advance);
    CHECK_EQ_U64(test, (uint64_t)font_kerning(&face, font_glyph(&face, 'W'), font_glyph(&face, 'W')), 0);
    CHECK_EQ_U64(test, font_glyph(&face, 0x0416), 0);
    CHECK(test, open_embedded(noto_mono_regular_cyrillic, noto_mono_regular_cyrillic_len));
    CHECK(test, font_glyph(&face, 0x0416) != 0);
    CHECK_EQ_U64(test, (uint64_t)font_advance(&face, font_glyph(&face, 0x0416)), (uint64_t)advance);
    CHECK_EQ_U64(test, font_glyph(&face, 0x03A9), 0);
}

CTEST_SUITE("font",
            { "opens_a_chunk_and_reads_its_header", opens_a_chunk_and_reads_its_header },
            { "refuses_a_truncated_font", refuses_a_truncated_font },
            { "maps_codepoints_to_glyphs", maps_codepoints_to_glyphs },
            { "a_replaced_font_answers_with_its_own_letters", a_replaced_font_answers_with_its_own_letters },
            { "letters_in_one_place_keep_their_own_glyph", letters_in_one_place_keep_their_own_glyph },
            { "two_open_fonts_keep_their_own_letters", two_open_fonts_keep_their_own_letters },
            { "reads_advances_and_kerning", reads_advances_and_kerning },
            { "reads_outlines", reads_outlines },
            { "mono_chunks_have_one_advance", mono_chunks_have_one_advance })
