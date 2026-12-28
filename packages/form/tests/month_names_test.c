#include "ctest/ctest.h"
#include "month_kit.h"

#include <string.h>

enum {
    wide_width = 798, wide_scale = 100, large_width = 1568, large_scale = 200,
    day_row = 2, day_column = 6, min_wide = 24, sign_factor = 6, sign_divisor = 7
};

static const char sixty_name[] = "Velvet Saturday Evening Lantern Garden Closing Showcase Parting Four";
static const char other_long[] = "Lantern Garden Closing Showcase Velvet Saturday Evening";
static const char forty_word[] = "Brightwatercandlenightmarketfestivalclub";

typedef struct {
    SdkPoint point;
    SdkSize size;
} Place;

static uint32_t word_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static JuiBytes words_of(const JuiDraw *draw) {
    return jui_frame_words(&month_engine.frame, draw);
}

static bool words_are(JuiBytes words, const char *text) {
    return words.length == word_length(text) && memcmp(words.bytes, text, words.length) == 0;
}

static bool words_end(JuiBytes words, const char *tail) {
    uint32_t length = word_length(tail);
    return words.length >= length && memcmp(words.bytes + words.length - length, tail, length) == 0;
}

static uint32_t wide_step(void) {
    uint32_t body = sdk_token(sdk_token_font_size_body);
    uint32_t sign = body * sign_factor / sign_divisor < 12 ? 12 : body * sign_factor / sign_divisor;
    uint32_t caption = sdk_token(sdk_token_line_height_caption);
    uint32_t line = (caption > sign ? caption : sign) + 2;
    return line > min_wide ? line : min_wide;
}

static uint32_t caption_line(void) {
    return sdk_token(sdk_token_line_height_caption);
}

static uint32_t entries_start(const JuiA11yRow *cell) {
    uint32_t body = sdk_token(sdk_token_font_size_body);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t number = sdk_height(sdk_value_size(28, 0, sdk_style_body));
    uint32_t sign_gap = body / sign_divisor > 2 ? body / sign_divisor : 2;
    return sdk_top(cell->point) + gap / 2 + number + sign_gap;
}

static bool entry_box(uint32_t slot, SdkPoint *point, SdkSize *size) {
    uint32_t node = month_node_of(slot);
    if (node >= month_engine.frame.nodes) {
        *point = 0;
        *size = 0;
        return false;
    }
    *point = month_engine.frame.point[node];
    *size = month_engine.frame.size[node];
    return true;
}

static const JuiDraw *entry_text(uint32_t slot) {
    uint32_t node = month_node_of(slot);
    if (node >= month_engine.frame.nodes) {
        return 0;
    }
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == node) {
            return draw;
        }
    }
    return 0;
}

static const JuiDraw *cell_draw(const JuiA11yRow *cell, uint32_t kind) {
    uint32_t left = sdk_left(cell->point), top = sdk_top(cell->point);
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        bool inside = sdk_left(draw->point) >= left && sdk_left(draw->point) < left + sdk_width(cell->size) &&
                      sdk_top(draw->point) >= top && sdk_top(draw->point) < top + sdk_height(cell->size);
        if (inside && draw->kind == kind) {
            return draw;
        }
    }
    return 0;
}

static const JuiDraw *cell_words(const JuiA11yRow *cell, const char *text) {
    uint32_t left = sdk_left(cell->point), top = sdk_top(cell->point);
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        bool inside = sdk_left(draw->point) >= left && sdk_left(draw->point) < left + sdk_width(cell->size) &&
                      sdk_top(draw->point) >= top && sdk_top(draw->point) < top + sdk_height(cell->size);
        if (inside && draw->kind == jui_draw_text && words_are(words_of(draw), text)) {
            return draw;
        }
    }
    return 0;
}

static bool text_box_inside(const JuiA11yRow *cell, const JuiDraw *draw) {
    if (draw == 0) {
        return false;
    }
    uint32_t left = sdk_left(cell->point), top = sdk_top(cell->point);
    uint32_t text_left = sdk_left(draw->point), text_top = sdk_top(draw->point);
    return text_left >= left && text_left + sdk_width(draw->size) <= left + sdk_width(cell->size) &&
           text_top >= top && text_top + sdk_height(draw->size) <= top + sdk_height(cell->size);
}

static bool entry_inside(const JuiA11yRow *cell, uint32_t slot) {
    SdkPoint point;
    SdkSize size;
    if (cell == 0 || !entry_box(slot, &point, &size)) {
        return false;
    }
    uint32_t left = sdk_left(cell->point), top = sdk_top(cell->point);
    return sdk_left(point) >= left && sdk_left(point) + sdk_width(size) <= left + sdk_width(cell->size) &&
           sdk_top(point) >= top && sdk_top(point) + sdk_height(size) <= top + sdk_height(cell->size);
}

static bool all_text_inside(const JuiA11yRow *cell) {
    uint32_t left = sdk_left(cell->point), top = sdk_top(cell->point);
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        bool inside = sdk_left(draw->point) >= left && sdk_left(draw->point) < left + sdk_width(cell->size) &&
                      sdk_top(draw->point) >= top && sdk_top(draw->point) < top + sdk_height(cell->size);
        if (draw->kind == jui_draw_text && inside && !text_box_inside(cell, draw)) {
            return false;
        }
    }
    return true;
}

static void start_one(ctest_t *test, const char *text, bool main, const char *tone) {
    (void)test;
    month_start_calendar(wide_width, wide_scale);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", text, 0, 0, tone, main, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
}

static void velvet_takes_two_lines(ctest_t *test) {
    start_one(test, "Velvet Saturday", false, 0);
    SdkPoint point = 0;
    SdkSize size = 0;
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    bool found = entry_box(1, &point, &size);
    const JuiDraw *text = entry_text(1);
    CHECK(test, cell != 0 && found);
    CHECK_EQ_U64(test, sdk_height(size), wide_step() * 2);
    CHECK(test, text != 0 && words_are(words_of(text), "Velvet Saturday"));
    CHECK(test, text_box_inside(cell, text));
}

static void sixty_letters_take_three_lines(ctest_t *test) {
    start_one(test, sixty_name, false, 0);
    SdkPoint point = 0;
    SdkSize size = 0;
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    bool found = entry_box(1, &point, &size);
    const JuiDraw *text = entry_text(1);
    CHECK(test, cell != 0 && found);
    CHECK_EQ_U64(test, sdk_height(size), wide_step() * 3);
    CHECK(test, text != 0 && words_end(words_of(text), "\xE2\x80\xA6"));
    CHECK(test, text != 0 && sdk_height(text->size) / caption_line() == 3);
    CHECK(test, entry_inside(cell, 1) && text_box_inside(cell, text));
}

static void one_word_stays_in_column(ctest_t *test) {
    start_one(test, forty_word, false, 0);
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    const JuiDraw *text = entry_text(1);
    CHECK(test, cell != 0 && text != 0);
    CHECK(test, entry_inside(cell, 1));
    CHECK(test, text_box_inside(cell, text));
    CHECK(test, words_end(words_of(text), "\xE2\x80\xA6"));
}

static void two_long_names_share_day(ctest_t *test) {
    month_start_calendar(wide_width, wide_scale);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", sixty_name, 0, 0, 0, false, true});
    month_add_entry(2, (MonthEntry){"2027-01-09", other_long, 0, 0, 0, false, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
    SdkPoint first = 0, second = 0;
    SdkSize first_size = 0, second_size = 0;
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    bool found = entry_box(1, &first, &first_size) && entry_box(2, &second, &second_size);
    CHECK(test, cell != 0 && found);
    CHECK_EQ_U64(test, sdk_height(first_size), wide_step() * 2);
    CHECK_EQ_U64(test, sdk_height(second_size), wide_step());
    CHECK_EQ_U64(test, sdk_top(second), sdk_top(first) + sdk_height(first_size));
    CHECK(test, sdk_top(second) + sdk_height(second_size) - sdk_top(first) <= wide_step() * 3);
    CHECK(test, entry_inside(cell, 2));
}

static bool three_boxes(SdkPoint *points, SdkSize *sizes) {
    bool found = entry_box(1, &points[0], &sizes[0]);
    found = entry_box(2, &points[1], &sizes[1]) && found;
    found = entry_box(3, &points[2], &sizes[2]) && found;
    return found;
}

static void three_long_names_take_one_line(ctest_t *test) {
    month_start_calendar(wide_width, wide_scale);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", sixty_name, 0, 0, 0, false, true});
    month_add_entry(2, (MonthEntry){"2027-01-09", other_long, 0, 0, 0, false, true});
    month_add_entry(3, (MonthEntry){"2027-01-09", forty_word, 0, 0, 0, false, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
    SdkPoint points[3] = {0};
    SdkSize sizes[3] = {0};
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    bool found = cell != 0 && three_boxes(points, sizes);
    CHECK(test, found);
    CHECK_EQ_U64(test, sdk_height(sizes[0]), wide_step());
    CHECK_EQ_U64(test, sdk_height(sizes[1]), wide_step());
    CHECK_EQ_U64(test, sdk_height(sizes[2]), wide_step());
    CHECK_EQ_U64(test, sdk_top(points[0]), entries_start(cell));
    CHECK_EQ_U64(test, sdk_top(points[1]), sdk_top(points[0]) + wide_step());
    CHECK_EQ_U64(test, sdk_top(points[2]), sdk_top(points[1]) + wide_step());
    CHECK(test, sdk_left(points[0]) == sdk_left(cell->point) + sdk_token(sdk_token_gap));
}

static void five_entries_show_two_and_more(ctest_t *test) {
    month_start_calendar(wide_width, wide_scale);
    month_setup_root("2027-01-09", "2027-01", 0);
    for (uint32_t i = 0; i < 5; i++) {
        month_add_entry(i + 1, (MonthEntry){"2027-01-09", sixty_name, 0, 0, 0, false, true});
    }
    month_attach_children();
    jui_engine_frame(&month_engine);
    SdkPoint first = 0, second = 0;
    SdkSize first_size = 0, second_size = 0;
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    bool found = entry_box(1, &first, &first_size) && entry_box(2, &second, &second_size);
    const JuiDraw *more = cell_words(cell, "3 more");
    CHECK(test, cell != 0 && found && more != 0);
    CHECK_EQ_U64(test, sdk_height(first_size), wide_step());
    CHECK_EQ_U64(test, sdk_height(second_size), wide_step());
    CHECK_EQ_U64(test, sdk_top(second), sdk_top(first) + wide_step());
    CHECK(test, sdk_top(more->point) > sdk_top(first));
}

static void start_pair(MonthEntry first, MonthEntry second) {
    month_start_calendar(wide_width, wide_scale);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, first);
    month_add_entry(2, second);
    month_attach_children();
    jui_engine_frame(&month_engine);
}

static void check_pair_heights(ctest_t *test, uint32_t first_lines, uint32_t second_lines) {
    SdkPoint first = 0, second = 0;
    SdkSize first_size = 0, second_size = 0;
    bool found = entry_box(1, &first, &first_size);
    found = entry_box(2, &second, &second_size) && found;
    CHECK(test, found);
    CHECK_EQ_U64(test, sdk_height(first_size), wide_step() * first_lines);
    CHECK_EQ_U64(test, sdk_height(second_size), wide_step() * second_lines);
    CHECK_EQ_U64(test, sdk_top(second), sdk_top(first) + sdk_height(first_size));
    CHECK(test, sdk_top(second) + sdk_height(second_size) - sdk_top(first) <= wide_step() * 3);
}

static void short_name_keeps_one_line(ctest_t *test) {
    MonthEntry short_entry = {"2027-01-09", "Opal", 0, 0, 0, false, true};
    MonthEntry long_entry = {"2027-01-09", sixty_name, 0, 0, 0, false, true};
    start_pair(short_entry, long_entry);
    check_pair_heights(test, 1, 2);
    start_pair(long_entry, short_entry);
    check_pair_heights(test, 2, 1);
}

static bool warning_ready(const JuiA11yRow *cell, bool found, const JuiDraw *text, const JuiDraw *icon) {
    return cell != 0 && found && text != 0 && icon != 0;
}

static void main_warning_wraps_under_start(ctest_t *test) {
    start_one(test, "Velvet Saturday", true, "warning");
    SdkPoint point = 0;
    SdkSize size = 0;
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    bool found = entry_box(1, &point, &size);
    const JuiDraw *text = entry_text(1);
    const JuiDraw *icon = cell_draw(cell, jui_draw_icon);
    if (!warning_ready(cell, found, text, icon)) {
        CHECK(test, false);
        return;
    }
    CHECK(test, cell != 0);
    CHECK_EQ_U64(test, sdk_height(size), wide_step() * 2);
    CHECK(test, sdk_height(text->size) >= caption_line() * 2);
    CHECK(test, sdk_left(text->point) > sdk_left(icon->point) + sdk_width(icon->size));
    CHECK_EQ_U64(test, sdk_top(text->point), sdk_top(point) + (wide_step() - caption_line()) / 2);
    CHECK(test, text_box_inside(cell, text));
    CHECK(test, month_draw_inside(cell, jui_draw_stroke));
}

static bool save_places(Place *places) {
    for (uint32_t i = 0; i < 2; i++) {
        if (!entry_box(i + 1, &places[i].point, &places[i].size)) {
            return false;
        }
        const JuiDraw *text = entry_text(i + 1);
        if (text == 0) {
            return false;
        }
        places[i + 2] = (Place){text->point, text->size};
    }
    return true;
}

static bool same_places(const Place *first, const Place *second) {
    for (uint32_t i = 0; i < 4; i++) {
        if (first[i].point != second[i].point || first[i].size != second[i].size) {
            return false;
        }
    }
    return true;
}

static void run_two_long(const char *chosen) {
    month_start_calendar(wide_width, wide_scale);
    month_setup_root(chosen, "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", sixty_name, 0, 0, 0, false, true});
    month_add_entry(2, (MonthEntry){"2027-01-09", other_long, 0, 0, 0, false, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
}

static void chosen_day_keeps_places(ctest_t *test) {
    Place chosen[4];
    run_two_long("2027-01-09");
    CHECK(test, save_places(chosen));
    Place other[4];
    run_two_long("2027-01-08");
    CHECK(test, save_places(other));
    CHECK(test, same_places(chosen, other));
}

static void large_text_stays_in_cell(ctest_t *test) {
    month_start_calendar(large_width, large_scale);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", sixty_name, 0, 0, 0, false, true});
    month_add_entry(2, (MonthEntry){"2027-01-09", other_long, 0, 0, 0, false, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *cell = month_cell_at(day_row, day_column);
    CHECK(test, cell != 0 && sdk_width(cell->size) == large_width / 7);
    CHECK(test, entry_inside(cell, 1) && entry_inside(cell, 2));
    CHECK(test, text_box_inside(cell, entry_text(1)) && text_box_inside(cell, entry_text(2)));
    CHECK(test, all_text_inside(cell));
}

CTEST_SUITE("month_names",
            { "velvet_takes_two_lines", velvet_takes_two_lines },
            { "sixty_letters_take_three_lines", sixty_letters_take_three_lines },
            { "one_word_stays_in_column", one_word_stays_in_column },
            { "two_long_names_share_day", two_long_names_share_day },
            { "three_long_names_take_one_line", three_long_names_take_one_line },
            { "five_entries_show_two_and_more", five_entries_show_two_and_more },
            { "short_name_keeps_one_line", short_name_keeps_one_line },
            { "main_warning_wraps_under_start", main_warning_wraps_under_start },
            { "chosen_day_keeps_places", chosen_day_keeps_places },
            { "large_text_stays_in_cell", large_text_stays_in_cell })
