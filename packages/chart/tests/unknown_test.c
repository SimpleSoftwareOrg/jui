#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "packages/chart/src/parts.h"
#include "screens.h"
#include "theme/theme_axes.h"

enum {
    places = 5,
    told_room = 512,
    huge = 9000000
};

static JuiEngine engine;

static const char *const days[places] = {"Mon", "Tue", "Wed", "Thu", "Fri"};
static const char *const paths[] = {"/first", "/second"};
static const char *const names[] = {"Bar", "Door"};
static const int32_t third[places] = {0, 0, 1, 0, 0};
static const int32_t all[places] = {1, 1, 1, 1, 1};

static void start(uint32_t kind, uint32_t labels) {
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    chart_screen(&engine, kind);
    chart_words(&engine, "/days", days, places);
    kit_slot_bound(&engine, slot_chart, labels, "/days");
}

static void series(uint32_t count, const int32_t *first, const int32_t *second) {
    chart_series_of(&engine, count, paths, names);
    chart_numbers(&engine, "/first", first, places);
    if (count > 1) {
        chart_numbers(&engine, "/second", second, places);
    }
}

static void unknown(uint32_t order, const int32_t *marks) {
    static const char *const marked[] = {"/firstMarks", "/secondMarks"};
    chart_numbers(&engine, marked[order], marks, places);
    kit_slot_bound(&engine, slot_first_series + order, chart_series_unknown, marked[order]);
}

static void bars_of(uint32_t count, const int32_t *first, const int32_t *second) {
    start(chart_bar_chart, chart_bar_chart_labels);
    series(count, first, second);
}

static uint32_t drawn(uint32_t kind) {
    uint32_t count = 0;
    jui_engine_frame(&engine);
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        count += engine.frame.draws[index].kind == kind ? 1 : 0;
    }
    return count;
}

static uint32_t written(const char *wanted) {
    uint32_t count = 0;
    jui_engine_frame(&engine);
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_text && kit_text_is(jui_frame_text(&engine.frame, draw->text_offset, draw->text_length), wanted)) {
            count++;
        }
    }
    return count;
}

static const char *told(void) {
    static char text[told_room];
    jui_engine_frame(&engine);
    for (uint32_t index = 0; index < engine.frame.a11y_count; index++) {
        const JuiA11y *entry = &engine.frame.a11y[index];
        if (entry->value_length > 0 && entry->value_length < sizeof text) {
            memcpy(text, engine.frame.text + entry->value_offset, entry->value_length);
            text[entry->value_length] = 0;
            return text;
        }
    }
    return "";
}

static void check_told(ctest_t *test, const char *wanted) {
    CHECK_EQ_STR(test, told(), wanted);
}

static void hover_day(uint32_t day) {
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_move, view_width * (day * 2 + 1) / (places * 2), view_height / 2);
}

static void an_unknown_bar_keeps_its_place_with_a_mark(ctest_t *test) {
    static const int32_t values[places] = {4, 7, 5, 6, 3};
    bars_of(1, values, NULL);
    CHECK_EQ_U64(test, drawn(jui_draw_fill), places);
    CHECK_EQ_U64(test, written("?"), 0);
    unknown(0, third);
    CHECK_EQ_U64(test, drawn(jui_draw_fill), places - 1);
    CHECK_EQ_U64(test, written("?"), 1);
    CHECK_EQ_U64(test, written("Wed"), 1);
}

static void a_nought_is_written_and_has_no_bar(ctest_t *test) {
    static const int32_t values[places] = {4, 7, 0, 6, 3};
    bars_of(1, values, NULL);
    CHECK_EQ_U64(test, drawn(jui_draw_fill), places - 1);
    CHECK_EQ_U64(test, written("0"), 2);
    CHECK_EQ_U64(test, written("?"), 0);
}

static void the_least_number_has_a_bar_beside_a_nought_and_an_unknown(ctest_t *test) {
    static const int32_t values[places] = {huge, 1, 0, 0, huge};
    static const int32_t fourth[places] = {0, 0, 0, 1, 0};
    bars_of(1, values, NULL);
    unknown(0, fourth);
    CHECK_EQ_U64(test, drawn(jui_draw_fill), places - 2);
    CHECK_EQ_U64(test, written("0"), 2);
    CHECK_EQ_U64(test, written("?"), 1);
}

static uint32_t least_height(void) {
    uint32_t least = view_height * chart_quarter;
    jui_engine_frame(&engine);
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_fill) {
            const SdkPoint *corners = engine.frame.points + draw->text_offset;
            least = chart_less(least, sdk_top(corners[1]) - sdk_top(corners[0]));
        }
    }
    return least / chart_quarter;
}

static void the_least_number_is_two_pixels_high_on_both_sides(ctest_t *test) {
    static const int32_t above[places] = {300, 1, 2, 200, 100};
    static const int32_t below[places] = {-300, -1, 200, 200, 100};
    bars_of(1, above, NULL);
    CHECK_EQ_U64(test, least_height(), 2);
    bars_of(1, below, NULL);
    CHECK_EQ_U64(test, least_height(), 2);
}

static void a_stack_of_noughts_is_one_nought(ctest_t *test) {
    static const int32_t values[places] = {4, 7, 0, 6, 3};
    bars_of(2, values, values);
    CHECK_EQ_U64(test, written("0"), 3);
    kit_slot_number(&engine, slot_chart, chart_bar_chart_stacked, 1);
    CHECK_EQ_U64(test, written("0"), 2);
    CHECK_EQ_U64(test, drawn(jui_draw_fill), (places - 1) * 2);
    unknown(1, third);
    CHECK_EQ_U64(test, written("0"), 1);
    CHECK_EQ_U64(test, written("?"), 1);
}

static void the_number_sent_there_is_in_no_scale(ctest_t *test) {
    static const int32_t values[places] = {4, 7, huge, 6, 3};
    bars_of(1, values, NULL);
    CHECK_EQ_U64(test, written("8"), 0);
    unknown(0, third);
    CHECK_EQ_U64(test, written("8"), 1);
    check_told(test, "3 to 7, not known: Wed");
}

static void the_hint_and_the_reader_use_the_same_words(ctest_t *test) {
    static const int32_t values[places] = {4, 7, 0, 6, 3};
    bars_of(1, values, NULL);
    unknown(0, third);
    hover_day(2);
    CHECK_EQ_U64(test, written("not known"), 1);
    CHECK_EQ_U64(test, written("0"), 1);
    kit_slot_text(&engine, slot_first_series, chart_series_unknown_label, "no count");
    CHECK_EQ_U64(test, written("no count"), 1);
    CHECK_EQ_U64(test, written("not known"), 0);
    check_told(test, "3 to 7, no count: Wed");
    hover_day(1);
    CHECK_EQ_U64(test, written("no count"), 0);
}

static void a_chosen_place_is_told_as_not_known(ctest_t *test) {
    static const int32_t values[places] = {4, 7, 0, 6, 3};
    bars_of(2, values, values);
    unknown(1, third);
    check_told(test, "Bar 0 to 7, Door 3 to 7, not known: Wed");
    jui_engine_frame(&engine);
    kit_click(&engine, view_width / 2 + 10, view_height / 2);
    check_told(test, "Wed: Bar 0, Door not known");
}

static void a_stack_leaves_it_out_and_says_so(ctest_t *test) {
    static const int32_t first[places] = {4, 7, 5, 6, 3};
    static const int32_t second[places] = {1, 1, huge, 1, 1};
    bars_of(2, first, second);
    kit_slot_number(&engine, slot_chart, chart_bar_chart_stacked, 1);
    unknown(1, third);
    CHECK_EQ_U64(test, drawn(jui_draw_fill), places * 2 - 1);
    CHECK_EQ_U64(test, written("?"), 1);
    CHECK_EQ_U64(test, written("8"), 1);
}

static void nothing_known_is_words_and_no_scale(ctest_t *test) {
    static const int32_t values[places] = {0, 0, 0, 0, 0};
    static const uint32_t kinds[] = {chart_bar_chart, chart_line_chart};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        start(kinds[index], 0);
        series(1, values, NULL);
        unknown(0, all);
        CHECK_EQ_U64(test, written("not known"), 1);
        CHECK_EQ_U64(test, written("0"), 0);
        CHECK_EQ_U64(test, written("?"), 0);
        CHECK_EQ_U64(test, written("Wed"), 1);
        CHECK_EQ_U64(test, drawn(jui_draw_fill), 0);
        check_told(test, "not known");
    }
}

static void a_gap_is_never_bridged(ctest_t *test) {
    static const int32_t values[places] = {4, 7, huge, 6, 3};
    start(chart_line_chart, chart_line_chart_labels);
    series(1, values, NULL);
    CHECK_EQ_U64(test, drawn(jui_draw_stroke), 1);
    unknown(0, third);
    CHECK_EQ_U64(test, drawn(jui_draw_stroke), 2);
    CHECK_EQ_U64(test, written("8"), 1);
}

static void a_day_between_two_gaps_is_a_dot(ctest_t *test) {
    static const int32_t values[places] = {4, 7, 5, 6, 3};
    static const int32_t around[places] = {0, 1, 0, 1, 0};
    start(chart_line_chart, chart_line_chart_labels);
    series(1, values, NULL);
    uint32_t swatches = drawn(jui_draw_arc);
    unknown(0, around);
    CHECK_EQ_U64(test, drawn(jui_draw_stroke), 0);
    CHECK_EQ_U64(test, drawn(jui_draw_arc), swatches + 3);
}

static void pie_of(const int32_t *values, const int32_t *marks) {
    start(chart_pie_chart, chart_pie_chart_labels);
    chart_numbers(&engine, "/shares", values, places);
    chart_numbers(&engine, "/marks", marks, places);
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_values, "/shares");
    kit_slot_bound(&engine, slot_chart, chart_pie_chart_unknown, "/marks");
    kit_slot_number(&engine, slot_chart, chart_pie_chart_donut, 1);
}

static uint32_t turned(void) {
    uint32_t turns = 0;
    jui_engine_frame(&engine);
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        uint32_t sweep = draw->kind == jui_draw_arc ? sdk_top(draw->text_offset) : 0;
        turns += sweep < sdk_turn_whole ? sweep : 0;
    }
    return turns;
}

static void a_pie_with_an_unknown_part_is_never_whole(ctest_t *test) {
    static const int32_t values[places] = {20, 30, huge, 40, 10};
    static const int32_t none[places] = {0, 0, 0, 0, 0};
    static const int32_t whole[places] = {20, 30, 0, 40, 10};
    pie_of(whole, none);
    CHECK_EQ_U64(test, turned(), sdk_turn_whole);
    CHECK_EQ_U64(test, written("?"), 0);
    check_told(test, "20%, 30%, 0%, 40%, 10%");
    pie_of(values, third);
    CHECK_EQ_U64(test, turned(), sdk_turn_whole / 4 * 3);
    CHECK_EQ_U64(test, written("?"), 1);
}

static void the_hint_of_a_part_gives_no_share_beside_an_unknown_one(ctest_t *test) {
    static const int32_t values[places] = {25, 25, 25, 25, 25};
    static const int32_t none[places] = {0, 0, 0, 0, 0};
    pie_of(values, none);
    jui_engine_frame(&engine);
    kit_click(&engine, view_height / 2 + 40, 30);
    check_told(test, "Mon: 25, 20.0%");
    CHECK_EQ_U64(test, written("20.0%"), 1);
    pie_of(values, third);
    jui_engine_frame(&engine);
    kit_click(&engine, view_height / 2 + 40, 30);
    check_told(test, "Mon: 25");
    CHECK_EQ_U64(test, written("25.0%"), 0);
    CHECK_EQ_U64(test, written("Mon"), 2);
}

static void an_unknown_part_is_no_slice_and_is_named(ctest_t *test) {
    static const int32_t values[places] = {25, 25, huge, 25, 25};
    pie_of(values, third);
    CHECK_EQ_U64(test, drawn(jui_draw_arc), places * 2 - 1);
    CHECK_EQ_U64(test, written("100"), 1);
    CHECK_EQ_U64(test, written("+ ?"), 1);
    CHECK_EQ_U64(test, written("not known"), 1);
    check_told(test, "Mon: 25, Tue: 25, Wed not known, Thu: 25, Fri: 25");
}

static void a_pie_of_nothing_known_shows_no_nought(ctest_t *test) {
    static const int32_t values[places] = {0, 0, 0, 0, 0};
    pie_of(values, all);
    CHECK_EQ_U64(test, drawn(jui_draw_arc), places);
    CHECK_EQ_U64(test, written("0"), 0);
    CHECK_EQ_U64(test, written("+ ?"), 0);
    CHECK_EQ_U64(test, written("not known"), places + 1);
}

CTEST_SUITE("chart_unknown",
            {"an_unknown_bar_keeps_its_place_with_a_mark", an_unknown_bar_keeps_its_place_with_a_mark},
            {"a_nought_is_written_and_has_no_bar", a_nought_is_written_and_has_no_bar},
            {"the_least_number_has_a_bar_beside_a_nought_and_an_unknown", the_least_number_has_a_bar_beside_a_nought_and_an_unknown},
            {"the_least_number_is_two_pixels_high_on_both_sides", the_least_number_is_two_pixels_high_on_both_sides},
            {"a_stack_of_noughts_is_one_nought", a_stack_of_noughts_is_one_nought},
            {"the_number_sent_there_is_in_no_scale", the_number_sent_there_is_in_no_scale},
            {"the_hint_and_the_reader_use_the_same_words", the_hint_and_the_reader_use_the_same_words},
            {"a_chosen_place_is_told_as_not_known", a_chosen_place_is_told_as_not_known},
            {"a_stack_leaves_it_out_and_says_so", a_stack_leaves_it_out_and_says_so},
            {"nothing_known_is_words_and_no_scale", nothing_known_is_words_and_no_scale},
            {"a_gap_is_never_bridged", a_gap_is_never_bridged},
            {"a_day_between_two_gaps_is_a_dot", a_day_between_two_gaps_is_a_dot},
            {"an_unknown_part_is_no_slice_and_is_named", an_unknown_part_is_no_slice_and_is_named},
            {"a_pie_with_an_unknown_part_is_never_whole", a_pie_with_an_unknown_part_is_never_whole},
            {"the_hint_of_a_part_gives_no_share_beside_an_unknown_one", the_hint_of_a_part_gives_no_share_beside_an_unknown_one},
            {"a_pie_of_nothing_known_shows_no_nought", a_pie_of_nothing_known_shows_no_nought})
