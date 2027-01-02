#include "ctest/ctest.h"
#include "text/edit/edit.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

enum { line_capacity = 8, area_capacity = 8, pixel = 64, size = 16 * pixel, line = 22 * pixel, wrap = 90 * pixel, caret_width = pixel };

static struct font_face faces[2];
static struct text_font font;
static struct text_line line_storage[line_capacity];
static struct text_lines lines = {line_storage, line_capacity, 0};
static struct render_area area_storage[area_capacity];
static struct text_areas areas = {area_storage, area_capacity, 0};
static struct text_style style;
static const char sample[] = "alpha beta gamma\n\xD0\xB4\xD0\xB5\xD0\xBB\xD1\x82\xD0\xB0 end";

static struct text_block open_block(const char *text, uint32_t length) {
    (void)font_open(&faces[0], noto_regular_latin, (uint32_t)noto_regular_latin_len);
    (void)font_open(&faces[1], noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len);
    font = (struct text_font){{&faces[0], &faces[1]}, {0, 1}, 2};
    style = (struct text_style){&font, size, {0, 0, 0, 255}};
    struct text_span span = {(const uint8_t *)text, length};
    (void)text_wrap(&style, span, wrap, &lines);
    struct text_block block = {&style, span, &lines, 10 * pixel, 20 * pixel, line};
    return block;
}

static void lines_and_carets_follow_the_wrap(ctest_t *test) {
    struct text_block block = open_block(sample, sizeof sample - 1);
    CHECK(test, lines.count >= 3);
    CHECK_EQ_U64(test, text_edit_line_of(&block, 0), 0);
    CHECK_EQ_U64(test, text_edit_line_of(&block, sizeof sample - 2), lines.count - 1);
    struct render_area first = text_edit_caret(&block, 0, caret_width);
    CHECK_EQ_U64(test, (uint64_t)first.left, 10 * pixel);
    CHECK_EQ_U64(test, (uint64_t)first.top, 20 * pixel);
    CHECK_EQ_U64(test, (uint64_t)first.height, line);
    struct render_area second = text_edit_caret(&block, lines.items[1].start, caret_width);
    CHECK_EQ_U64(test, (uint64_t)second.left, 10 * pixel);
    CHECK_EQ_U64(test, (uint64_t)second.top, 20 * pixel + line);
    CHECK(test, text_edit_caret(&block, 3, caret_width).left > first.left);
}

static void hits_return_the_caret_index(ctest_t *test) {
    struct text_block block = open_block(sample, sizeof sample - 1);
    for (uint32_t index = 0; index < sizeof sample - 1; index = text_edit_next_cluster(block.span, index)) {
        struct render_area caret = text_edit_caret(&block, index, caret_width);
        uint32_t hit = text_edit_hit(&block, caret.left, caret.top + line / 2);
        if (index != text_edit_line_end(&block, index) || index == text_edit_line_start(&block, index)) {
            CHECK_EQ_U64(test, hit, index);
        }
    }
    CHECK_EQ_U64(test, text_edit_hit(&block, 0, 0), 0);
    CHECK_EQ_U64(test, text_edit_hit(&block, 1000 * pixel, 1000 * pixel), sizeof sample - 1);
}

static void line_ends_drop_the_break(ctest_t *test) {
    struct text_block block = open_block(sample, sizeof sample - 1);
    uint32_t newline = 16;
    CHECK_EQ_U64(test, text_edit_line_end(&block, newline - 1), newline);
    CHECK_EQ_U64(test, text_edit_line_start(&block, newline + 3), newline + 1);
    uint32_t wrapped = text_edit_line_end(&block, 0);
    CHECK_EQ_U64(test, (uint64_t)sample[wrapped], ' ');
    CHECK_EQ_U64(test, text_edit_line_end(&block, sizeof sample - 2), sizeof sample - 1);
}

static void vertical_moves_keep_the_column(ctest_t *test) {
    struct text_block block = open_block(sample, sizeof sample - 1);
    struct render_area caret = text_edit_caret(&block, 2, caret_width);
    uint32_t below = text_edit_vertical(&block, 2, caret.left, 1);
    CHECK_EQ_U64(test, text_edit_line_of(&block, below), 1);
    CHECK_EQ_U64(test, text_edit_vertical(&block, below, caret.left, -1), 2);
    CHECK_EQ_U64(test, text_edit_vertical(&block, 2, caret.left, -1), 0);
    CHECK_EQ_U64(test, text_edit_vertical(&block, sizeof sample - 2, caret.left, 1), sizeof sample - 1);
}

static void selection_and_underline_cover_each_line(ctest_t *test) {
    struct text_block block = open_block(sample, sizeof sample - 1);
    struct text_range all = {0, sizeof sample - 1};
    text_edit_selection(&block, all, &areas);
    CHECK_EQ_U64(test, areas.count, lines.count);
    CHECK_EQ_U64(test, (uint64_t)areas.items[1].top, 20 * pixel + line);
    struct text_range word = {6, 10};
    text_edit_selection(&block, word, &areas);
    CHECK_EQ_U64(test, areas.count, 1);
    CHECK(test, areas.items[0].width > 0);
    text_edit_underline(&block, word, &areas);
    CHECK_EQ_U64(test, areas.count, 1);
    CHECK_EQ_U64(test, (uint64_t)areas.items[0].height, pixel);
    CHECK(test, areas.items[0].top > text_edit_baseline(&block, text_edit_line_of(&block, 6)));
    struct text_range empty = {4, 4};
    text_edit_selection(&block, empty, &areas);
    CHECK_EQ_U64(test, areas.count, 0);
}

static void empty_text_has_one_line(ctest_t *test) {
    struct text_block block = open_block("", 0);
    CHECK_EQ_U64(test, text_edit_line_of(&block, 0), 0);
    CHECK_EQ_U64(test, (uint64_t)text_edit_caret(&block, 0, caret_width).left, 10 * pixel);
    CHECK_EQ_U64(test, text_edit_hit(&block, 50 * pixel, 30 * pixel), 0);
    CHECK_EQ_U64(test, text_edit_vertical(&block, 0, 0, 1), 0);
}

CTEST_SUITE("edit_geometry",
            {"lines_and_carets_follow_the_wrap", lines_and_carets_follow_the_wrap},
            {"hits_return_the_caret_index", hits_return_the_caret_index},
            {"line_ends_drop_the_break", line_ends_drop_the_break},
            {"vertical_moves_keep_the_column", vertical_moves_keep_the_column},
            {"selection_and_underline_cover_each_line", selection_and_underline_cover_each_line},
            {"empty_text_has_one_line", empty_text_has_one_line})
