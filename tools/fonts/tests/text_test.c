#include "ctest/ctest.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_greek.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "text/layout/layout.h"
#include "tools/fonts/probe/probe.h"

enum {
    atlas_side = 256,
    line_capacity = 8,
    chunk_count = 13,
    pixel = 64,
    short_text = 6
};

static uint8_t atlas_texels[atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct font_face faces[3];
static struct text_font font;
static struct text_line line_storage[line_capacity];
static const struct render_colour ink = {20, 24, 32, 255};

static struct text_span span_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    struct text_span span = {(const uint8_t *)text, length};
    return span;
}

static bool open_fonts(void) {
    bool opened = font_open(&faces[0], noto_regular_latin, (uint32_t)noto_regular_latin_len);
    opened = font_open(&faces[1], noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len) && opened;
    opened = font_open(&faces[2], noto_regular_greek, (uint32_t)noto_regular_greek_len) && opened;
    opened = text_atlas_reset(&atlas, atlas_texels, atlas_side) && opened;
    font.count = 3;
    for (uint32_t index = 0; index < font.count; index++) {
        font.faces[index] = &faces[index];
        font.atlas_faces[index] = text_atlas_add_face(&atlas, &faces[index]);
    }
    return opened;
}

static const char *const sample_titles[] = {"latin 1x", "latin 2x", "bulgarian 1x", "bulgarian 2x", "greek 1x", "greek 2x", "shared atlas", "icons", "components 1x", "components 2x"};

static void every_sample_matches_its_golden(ctest_t *test) {
    for (uint32_t index = chunk_count; index < probe_count(); index++) {
        uint64_t digest = probe_digest(index);
        if (digest != probe_expected(index)) {
            CHECK_EQ_STR(test, sample_titles[index - chunk_count], "");
        }
        CHECK_EQ_U64(test, digest, probe_expected(index));
    }
}

static void kerning_tightens_pairs(ctest_t *test) {
    CHECK(test, open_fonts());
    struct text_style style = {&font, 48 * pixel, ink};
    int32_t pair = text_width(&style, span_of("AV"));
    int32_t apart = text_width(&style, span_of("A")) + text_width(&style, span_of("V"));
    CHECK(test, pair < apart);
}

static void caret_and_hit_agree(ctest_t *test) {
    CHECK(test, open_fonts());
    struct text_style style = {&font, 16 * pixel, ink};
    struct text_span word = span_of("café ж");
    int32_t after_e = text_caret(&style, word, 3);
    CHECK_EQ_U64(test, text_hit(&style, word, after_e), 3);
    int32_t mark = text_caret(&style, word, 4);
    CHECK(test, text_hit(&style, word, mark) != 4);
    CHECK(test, text_hit(&style, word, mark + 1) != 4);
    CHECK_EQ_U64(test, text_hit(&style, word, -pixel), 0);
    CHECK_EQ_U64(test, text_hit(&style, word, text_width(&style, word) + pixel), word.length);
}

static void wrap_keeps_words(ctest_t *test) {
    CHECK(test, open_fonts());
    struct text_style style = {&font, 16 * pixel, ink};
    struct text_lines lines = {line_storage, line_capacity, 0};
    struct text_span text = span_of("one two three\nfour");
    CHECK(test, text_wrap(&style, text, text_width(&style, span_of("one two")) + 1, &lines));
    CHECK_EQ_U64(test, lines.count, 3);
    CHECK_EQ_U64(test, lines.items[0].end, 8);
    CHECK_EQ_U64(test, lines.items[0].width, text_width(&style, span_of("one two")));
    CHECK_EQ_U64(test, lines.items[1].start, 8);
    CHECK_EQ_U64(test, lines.items[1].end, 14);
    CHECK_EQ_U64(test, lines.items[2].start, 14);
}

static void check_soft(ctest_t *test, int32_t width, uint32_t end, int32_t wide) {
    struct text_style style = {&font, 16 * pixel, ink};
    struct text_span word = span_of("Donau\u00ADdampf\u00ADschiff");
    struct text_line line = text_next_line(&style, word, 0, width);
    CHECK_EQ_U64(test, line.end, end);
    CHECK_EQ_U64(test, (uint64_t)line.width, (uint64_t)wide);
    CHECK_EQ_U64(test, text_breaks_softly(word, line.end), end < word.length ? 1 : 0);
}

static void a_soft_hyphen_shows_only_at_a_break(ctest_t *test) {
    enum { first_part = 7, second_part = 14, whole = 20 };
    CHECK(test, open_fonts());
    struct text_style style = {&font, 16 * pixel, ink};
    int32_t hyphen = text_width(&style, span_of("-"));
    int32_t one = text_width(&style, span_of("Donau")) + hyphen;
    int32_t two = text_width(&style, span_of("Donau\u200Bdampf")) + hyphen;
    int32_t all = text_width(&style, span_of("Donau\u200Bdampf\u200Bschiff"));
    check_soft(test, all, whole, all);
    check_soft(test, two, second_part, two);
    check_soft(test, two - 1, first_part, one);
}

static void check_long_word(ctest_t *test, const char *word, uint32_t letter_bytes) {
    CHECK(test, open_fonts());
    struct text_style style = {&font, 16 * pixel, ink};
    struct text_lines lines = {line_storage, line_capacity, 0};
    struct text_span text = span_of(word);
    int32_t room = text_width(&style, text) / 3;
    CHECK(test, text_wrap(&style, text, room, &lines));
    CHECK(test, lines.count >= 3);
    uint32_t start = 0;
    for (uint32_t index = 0; index < lines.count; index++) {
        struct text_line line = lines.items[index];
        struct text_span part = {text.bytes + line.start, line.end - line.start};
        CHECK_EQ_U64(test, line.start, start);
        CHECK_EQ_U64(test, part.length % letter_bytes, 0);
        CHECK(test, part.length > 0 && line.width <= room);
        CHECK_EQ_U64(test, line.width, text_width(&style, part));
        start = line.end;
    }
    CHECK_EQ_U64(test, start, text.length);
}

static void a_word_wider_than_its_line_breaks_between_letters(ctest_t *test) {
    check_long_word(test, "aaaaaaaaaaaaaaaaaaaa", 1);
    check_long_word(test, "жжжжжжжжжжжжжжжжжжжж", 2);
    check_long_word(test, "ႠႠႠႠႠႠႠႠႠႠႠႠႠႠႠႠႠႠႠႠ", 3);
    check_long_word(test, "𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷𐐷", 4);
}

static void a_mark_stays_with_its_letter(ctest_t *test) {
    check_long_word(test, "ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81ж\xCC\x81", 4);
}

static void words_after_a_long_word_go_on(ctest_t *test) {
    CHECK(test, open_fonts());
    struct text_style style = {&font, 16 * pixel, ink};
    struct text_lines lines = {line_storage, line_capacity, 0};
    struct text_span text = span_of("up aaaaaaaaaa bb cc");
    CHECK(test, text_wrap(&style, text, text_width(&style, span_of("aaaaaa")), &lines));
    CHECK_EQ_U64(test, lines.count, 4);
    CHECK_EQ_U64(test, lines.items[1].start, 3);
    CHECK_EQ_U64(test, lines.items[1].end, 9);
    CHECK_EQ_U64(test, lines.items[2].end, 14);
    CHECK_EQ_U64(test, lines.items[3].start, 14);
}

static uint32_t standing_lines(const struct text_style *style, struct text_span text, int32_t width) {
    uint32_t standing = 0;
    for (uint32_t start = 0; start < text.length;) {
        struct text_line line = text_next_line(style, text, start, width);
        bool moved = line.start == start && line.end > start && line.end <= text.length;
        standing += moved ? 0 : 1;
        start = moved ? line.end : text.length;
    }
    return standing;
}

static void a_line_always_moves_on(ctest_t *test) {
    static const uint8_t alphabet[] = {'a', ' ', '\n', '\r', 0, 0x80, 0xCC, 0xF0};
    static const int32_t widths[] = {0, 1, pixel, 16 * pixel};
    CHECK(test, open_fonts());
    struct text_style style = {&font, 16 * pixel, ink};
    uint8_t bytes[short_text];
    uint32_t standing = 0;
    for (uint32_t number = 0; number < 1U << (3 * short_text); number++) {
        for (uint32_t i = 0; i < short_text; i++) {
            bytes[i] = alphabet[number >> (3 * i) & 7];
        }
        standing += standing_lines(&style, (struct text_span){bytes, 1 + number % short_text}, widths[number / short_text % 4]);
        standing += standing_lines(&style, (struct text_span){bytes, short_text}, widths[number % 4]);
    }
    CHECK_EQ_U64(test, standing, 0);
}

static void bad_utf8_is_replaced(ctest_t *test) {
    const uint8_t bytes[] = {0xC3, 0xA9, 0xE2, 0x82, 0x41, 0xF8, 0xED, 0xA0, 0x80};
    struct text_span span = {bytes, sizeof bytes};
    uint32_t offset = 0;
    CHECK_EQ_U64(test, text_decode(span, &offset), 0xE9);
    CHECK_EQ_U64(test, text_decode(span, &offset), text_replacement);
    CHECK_EQ_U64(test, text_decode(span, &offset), 'A');
    CHECK_EQ_U64(test, text_decode(span, &offset), text_replacement);
    CHECK_EQ_U64(test, text_decode(span, &offset), text_replacement);
    CHECK_EQ_U64(test, offset, sizeof bytes);
}

CTEST_SUITE("text",
            { "every_sample_matches_its_golden", every_sample_matches_its_golden },
            { "kerning_tightens_pairs", kerning_tightens_pairs },
            { "caret_and_hit_agree", caret_and_hit_agree },
            { "wrap_keeps_words", wrap_keeps_words },
            { "a_soft_hyphen_shows_only_at_a_break", a_soft_hyphen_shows_only_at_a_break },
            { "a_word_wider_than_its_line_breaks_between_letters", a_word_wider_than_its_line_breaks_between_letters },
            { "a_mark_stays_with_its_letter", a_mark_stays_with_its_letter },
            { "words_after_a_long_word_go_on", words_after_a_long_word_go_on },
            { "a_line_always_moves_on", a_line_always_moves_on },
            { "bad_utf8_is_replaced", bad_utf8_is_replaced })
