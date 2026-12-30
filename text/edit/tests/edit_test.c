#include "ctest/ctest.h"
#include "text/breaks/breaks.h"
#include "text/edit/edit.h"

static struct text_span span_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    struct text_span span = {(const uint8_t *)text, length};
    return span;
}

static void clusters_keep_marks_and_crlf_whole(ctest_t *test) {
    struct text_span marked = span_of("e\xCC\x81x");
    CHECK_EQ_U64(test, text_edit_next_cluster(marked, 0), 3);
    CHECK_EQ_U64(test, text_edit_previous_cluster(marked, 3), 0);
    CHECK_EQ_U64(test, text_edit_next_cluster(marked, 3), 4);
    CHECK_EQ_U64(test, text_edit_next_cluster(marked, 4), 4);
    struct text_span crlf = span_of("a\r\nb");
    CHECK_EQ_U64(test, text_edit_next_cluster(crlf, 1), 3);
    CHECK_EQ_U64(test, text_edit_previous_cluster(crlf, 3), 1);
    struct text_span cyrillic = span_of("\xD0\xB6\xD0\xBA");
    CHECK_EQ_U64(test, text_edit_next_cluster(cyrillic, 0), 2);
    CHECK_EQ_U64(test, text_edit_previous_cluster(cyrillic, 0), 0);
}

static void words_skip_punctuation_and_spaces(ctest_t *test) {
    struct text_span text = span_of("Hello, \xD1\x81\xD0\xB2\xD1\x8F\xD1\x82! foo_bar 42");
    CHECK_EQ_U64(test, text_edit_next_word(text, 0), 5);
    CHECK_EQ_U64(test, text_edit_next_word(text, 5), 15);
    CHECK_EQ_U64(test, text_edit_next_word(text, 15), 24);
    CHECK_EQ_U64(test, text_edit_next_word(text, 24), 27);
    CHECK_EQ_U64(test, text_edit_previous_word(text, 27), 25);
    CHECK_EQ_U64(test, text_edit_previous_word(text, 25), 17);
    CHECK_EQ_U64(test, text_edit_previous_word(text, 17), 7);
    CHECK_EQ_U64(test, text_edit_previous_word(text, 7), 0);
}

static void word_at_selects_the_word_or_one_cluster(ctest_t *test) {
    struct text_span text = span_of("Hello, \xD1\x81\xD0\xB2\xD1\x8F\xD1\x82!");
    struct text_range inside = text_edit_word_at(text, 9);
    CHECK_EQ_U64(test, inside.start, 7);
    CHECK_EQ_U64(test, inside.end, 15);
    struct text_range comma = text_edit_word_at(text, 6);
    CHECK_EQ_U64(test, comma.start, 6);
    CHECK_EQ_U64(test, comma.end, 7);
    struct text_range after = text_edit_word_at(text, 5);
    CHECK_EQ_U64(test, after.start, 0);
    CHECK_EQ_U64(test, after.end, 5);
}

static void word_at_stops_before_line_break(ctest_t *test) {
    struct text_span dot = span_of("Hello there.\nNext line");
    struct text_range at_dot = text_edit_word_at(dot, 12);
    CHECK_EQ_U64(test, at_dot.start, 11);
    CHECK_EQ_U64(test, at_dot.end, 12);
    struct text_span comma = span_of("Hello there,\nNext line");
    struct text_range at_comma = text_edit_word_at(comma, 12);
    CHECK_EQ_U64(test, at_comma.start, 11);
    CHECK_EQ_U64(test, at_comma.end, 12);
    struct text_span blank = span_of("Hello there.\n\nNext line");
    struct text_range before_blank = text_edit_word_at(blank, 12);
    CHECK_EQ_U64(test, before_blank.start, 11);
    CHECK_EQ_U64(test, before_blank.end, 12);
    struct text_range on_blank = text_edit_word_at(blank, 13);
    CHECK_EQ_U64(test, on_blank.start, 13);
    CHECK_EQ_U64(test, on_blank.end, 14);
    struct text_span trailing = span_of("Hello there.\n");
    struct text_range before_end = text_edit_word_at(trailing, 12);
    CHECK_EQ_U64(test, before_end.start, 11);
    CHECK_EQ_U64(test, before_end.end, 12);
    struct text_range at_end = text_edit_word_at(trailing, 13);
    CHECK_EQ_U64(test, at_end.start, 13);
    CHECK_EQ_U64(test, at_end.end, 13);
}

static void word_at_keeps_crlf_and_middle_of_line(ctest_t *test) {
    struct text_span crlf = span_of("Hello there.\r\n\r\nNext line");
    struct text_range before_crlf = text_edit_word_at(crlf, 12);
    CHECK_EQ_U64(test, before_crlf.start, 11);
    CHECK_EQ_U64(test, before_crlf.end, 12);
    struct text_range on_empty = text_edit_word_at(crlf, 14);
    CHECK_EQ_U64(test, on_empty.start, 14);
    CHECK_EQ_U64(test, on_empty.end, 16);
    struct text_span middle = span_of("Hello there. Next line");
    struct text_range space = text_edit_word_at(middle, 12);
    CHECK_EQ_U64(test, space.start, 12);
    CHECK_EQ_U64(test, space.end, 13);
    struct text_span start = span_of("\nNext line");
    struct text_range first = text_edit_word_at(start, 0);
    CHECK_EQ_U64(test, first.start, 0);
    CHECK_EQ_U64(test, first.end, 1);
    struct text_span tab = span_of("Hello there.\t\nNext line");
    struct text_range before_tab = text_edit_word_at(tab, 13);
    CHECK_EQ_U64(test, before_tab.start, 12);
    CHECK_EQ_U64(test, before_tab.end, 13);
    struct text_span marked = span_of("a.\xCC\x81\n");
    struct text_range mark = text_edit_word_at(marked, 4);
    CHECK_EQ_U64(test, mark.start, 1);
    CHECK_EQ_U64(test, mark.end, 4);
    struct text_span spaced = span_of("Hello there. \nNext line");
    struct text_range end_space = text_edit_word_at(spaced, 13);
    CHECK_EQ_U64(test, end_space.start, 12);
    CHECK_EQ_U64(test, end_space.end, 13);
}

static void word_parts_follow_the_letter_classes(ctest_t *test) {
    CHECK(test, breaks_word_part('a'));
    CHECK(test, breaks_word_part('7'));
    CHECK(test, breaks_word_part(0x0436));
    CHECK(test, breaks_word_part(0x03B1));
    CHECK(test, !breaks_word_part('#'));
    CHECK(test, !breaks_word_part(0xD7));
    CHECK(test, !breaks_word_part(0x2014));
    CHECK(test, !breaks_word_part(' '));
}

static void a_sequence_stops_only_at_its_end(ctest_t *test) {
    static const char *const sequences[] = {
        "e\xCC\x81",
        "\xF0\x9F\x87\xA7\xF0\x9F\x87\xAC",
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7",
        "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD",
        "\xE2\x9D\xA4\xEF\xB8\x8F",
        "1\xEF\xB8\x8F\xE2\x83\xA3",
    };
    for (uint32_t index = 0; index < sizeof sequences / sizeof sequences[0]; index++) {
        struct text_span span = span_of(sequences[index]);
        CHECK_EQ_U64(test, text_edit_next_cluster(span, 0), span.length);
        CHECK_EQ_U64(test, text_edit_previous_cluster(span, span.length), 0);
    }
}

static void an_emoji_is_passed_in_one_step(ctest_t *test) {
    struct text_span family = span_of("a\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7");
    CHECK_EQ_U64(test, text_edit_next_cluster(family, 1), family.length);
    CHECK_EQ_U64(test, text_edit_previous_cluster(family, family.length), 1);
    struct text_span flags = span_of("\xF0\x9F\x87\xA7\xF0\x9F\x87\xAC\xF0\x9F\x87\xA9\xF0\x9F\x87\xAA");
    CHECK_EQ_U64(test, text_edit_next_cluster(flags, 0), 8);
    CHECK_EQ_U64(test, text_edit_previous_cluster(flags, 16), 8);
}

CTEST_SUITE("edit",
            {"a_sequence_stops_only_at_its_end", a_sequence_stops_only_at_its_end},
            {"an_emoji_is_passed_in_one_step", an_emoji_is_passed_in_one_step},
            {"clusters_keep_marks_and_crlf_whole", clusters_keep_marks_and_crlf_whole},
            {"words_skip_punctuation_and_spaces", words_skip_punctuation_and_spaces},
            {"word_at_selects_the_word_or_one_cluster", word_at_selects_the_word_or_one_cluster},
            {"word_at_stops_before_line_break", word_at_stops_before_line_break},
            {"word_at_keeps_crlf_and_middle_of_line", word_at_keeps_crlf_and_middle_of_line},
            {"word_parts_follow_the_letter_classes", word_parts_follow_the_letter_classes})
