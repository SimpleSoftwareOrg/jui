#include <string.h>

#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "text/layout/layout.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum {
    first_sign = 0x21,
    last_sign = 0x7E,
    signs = last_sign - first_sign + 1,
    unused_faces = signs * signs + 256,
    font_room = 65536,
    text_size = 200 * render_subpixels,
    text_count = 4
};

static const char *const texts[text_count] = {
    "AVATAR Type: To Wave, Yes. LTV",
    "Поръчка за маса 12, ГАТА, УДАР, Тодор",
    "Taxi до гара Т. 14:30",
    "Wo. Va, Ta; Te-Ty",
};

static const char short_text[] = "AVATAR";

static struct font_face face;
static struct font_face unused[unused_faces];
static uint32_t used;
static int32_t distances[signs * signs];
static uint8_t own_font[font_room];

static bool open_font(const uint8_t *bytes, size_t size) {
    return font_open(&face, bytes, (uint32_t)size);
}

static bool add_font(uint32_t file, const uint8_t *bytes, size_t size) {
    return jui_fonts_add(file, bytes, (uint32_t)size);
}

static const struct font_face *never_asked(const struct font_face *source) {
    unused[used] = *source;
    used++;
    return &unused[used - 1];
}

static int32_t kerning_of(const struct font_face *asked, uint32_t left, uint32_t right) {
    return font_kerning(asked, font_glyph(asked, left), font_glyph(asked, right));
}

static void pairs_in_one_place_keep_their_own_distance(ctest_t *test) {
    CHECK(test, open_font(noto_regular_latin, noto_regular_latin_len));
    for (uint32_t pair = 0; pair < signs * signs; pair++) {
        distances[pair] = kerning_of(never_asked(&face), first_sign + pair / signs, first_sign + pair % signs);
    }
    uint32_t wrong = 0;
    for (uint32_t pair = 0; pair < signs * signs; pair++) {
        wrong += kerning_of(&face, first_sign + pair / signs, first_sign + pair % signs) != distances[pair] ? 1 : 0;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void take_kerning_out(const struct font_face *font) {
    memset(own_font + font->positioning, 0, sizeof(uint32_t));
}

static void a_font_in_the_same_place_brings_its_own_distances(ctest_t *test) {
    memcpy(own_font, noto_regular_latin, noto_regular_latin_len);
    CHECK(test, open_font(own_font, noto_regular_latin_len));
    CHECK(test, kerning_of(&face, 'A', 'V') < 0);
    take_kerning_out(&face);
    CHECK(test, open_font(own_font, noto_regular_latin_len));
    CHECK(test, kerning_of(&face, 'A', 'V') == 0);
}

static struct text_span span_of(const char *text) {
    struct text_span span = {(const uint8_t *)text, (uint32_t)strlen(text)};
    return span;
}

static int32_t width_in(const struct text_font *font, const char *text) {
    struct text_style style = {font, text_size, {0, 0, 0, 0}};
    return text_width(&style, span_of(text));
}

static int32_t first_width(const char *text) {
    struct text_font font = *jui_fonts_current().regular;
    for (uint32_t i = 0; i < font.count; i++) {
        font.faces[i] = never_asked(font.faces[i]);
    }
    return width_in(&font, text);
}

static void check_widths(ctest_t *test) {
    int32_t widths[text_count];
    for (uint32_t i = 0; i < text_count; i++) {
        widths[i] = first_width(texts[i]);
    }
    for (uint32_t i = 0; i < text_count; i++) {
        CHECK(test, width_in(jui_fonts_current().regular, texts[i]) == widths[i]);
    }
}

static bool add_own_font(void) {
    memcpy(own_font, noto_regular_latin, noto_regular_latin_len);
    return add_font(jui_font_noto_regular, own_font, noto_regular_latin_len);
}

static void a_chunk_added_later_gives_the_widths_of_a_new_core(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, add_own_font());
    int32_t narrow = width_in(jui_fonts_current().regular, texts[1]);
    check_widths(test);
    CHECK(test, add_font(jui_font_noto_regular + 1, noto_regular_cyrillic, noto_regular_cyrillic_len));
    CHECK(test, width_in(jui_fonts_current().regular, texts[1]) != narrow);
    check_widths(test);
}

static void a_replaced_chunk_gives_the_widths_of_a_new_core(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, add_own_font());
    int32_t kerned = width_in(jui_fonts_current().regular, short_text);
    take_kerning_out(jui_fonts_current().regular->faces[0]);
    jui_fonts_reset(NULL);
    CHECK(test, add_font(jui_font_noto_regular, own_font, noto_regular_latin_len));
    CHECK(test, width_in(jui_fonts_current().regular, short_text) > kerned);
    check_widths(test);
}

static void a_known_text_reads_no_kerning_from_the_font(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, add_own_font());
    int32_t kerned = width_in(jui_fonts_current().regular, short_text);
    take_kerning_out(jui_fonts_current().regular->faces[0]);
    CHECK(test, width_in(jui_fonts_current().regular, short_text) == kerned);
    CHECK(test, first_width(short_text) > kerned);
}

CTEST_SUITE("kerning",
            { "pairs_in_one_place_keep_their_own_distance", pairs_in_one_place_keep_their_own_distance },
            { "a_font_in_the_same_place_brings_its_own_distances", a_font_in_the_same_place_brings_its_own_distances },
            { "a_chunk_added_later_gives_the_widths_of_a_new_core", a_chunk_added_later_gives_the_widths_of_a_new_core },
            { "a_replaced_chunk_gives_the_widths_of_a_new_core", a_replaced_chunk_gives_the_widths_of_a_new_core },
            { "a_known_text_reads_no_kerning_from_the_font", a_known_text_reads_no_kerning_from_the_font })
