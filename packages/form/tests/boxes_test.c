#include <stdio.h>

#include "ctest/ctest.h"
#include "month_kit.h"

#include "core/host/fonts.h"
#include "core/host/host.h"
#include "theme/theme_axes.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/noto_semibold_latin.h"
#include "tools/fonts/chunks/roboto_medium_latin.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

static double channel_linear(uint32_t value) {
    double part = (double)value / 255.0;
    double lifted = (part + 0.055) / 1.055;
    double linear = lifted * lifted;
    double root = 1.0;
    for (uint32_t step = 0; step < 60; step++) {
        double fourth = root * root * root * root;
        root -= (fourth * root - linear) / (5.0 * fourth);
    }
    return part <= 0.04045 ? part / 12.92 : linear * root;
}

static uint32_t contrast_hundredths(uint32_t first, uint32_t second) {
    double lum_first = 0.2126 * channel_linear(first >> 24) + 0.7152 * channel_linear((first >> 16) & 255u) +
                       0.0722 * channel_linear((first >> 8) & 255u) + 0.05;
    double lum_second = 0.2126 * channel_linear(second >> 24) + 0.7152 * channel_linear((second >> 16) & 255u) +
                        0.0722 * channel_linear((second >> 8) & 255u) + 0.05;
    double ratio = lum_first > lum_second ? lum_first / lum_second : lum_second / lum_first;
    return (uint32_t)(ratio * 100.0);
}

static uint32_t blended_over(uint32_t top, uint32_t bottom) {
    uint32_t alpha = top & 255u;
    uint32_t inverse = 255u - alpha;
    uint32_t red = (((top >> 24) & 255u) * alpha + ((bottom >> 24) & 255u) * inverse) / 255u;
    uint32_t green = (((top >> 16) & 255u) * alpha + ((bottom >> 16) & 255u) * inverse) / 255u;
    uint32_t blue = (((top >> 8) & 255u) * alpha + ((bottom >> 8) & 255u) * inverse) / 255u;
    return red << 24 | green << 16 | blue << 8 | 255u;
}

static uint32_t error_frame_style(void) {
    return sdk_box_day | (uint32_t)sdk_variant_error << sdk_variant_shift;
}

static uint32_t disabled_frame_style(void) {
    return sdk_box_day | (uint32_t)sdk_variant_disabled << sdk_variant_shift;
}

static bool framed(const JuiA11yRow *cell) {
    return month_has_rect(cell, sdk_box_day) || month_has_rect(cell, sdk_box_day_warning) ||
           month_has_rect(cell, error_frame_style()) || month_has_rect(cell, disabled_frame_style());
}

static bool warning_framed(const JuiA11yRow *cell) {
    return month_has_rect(cell, sdk_box_day_warning);
}

static bool inside_cell_of(const JuiA11yRow *cell, SdkPoint where) {
    uint32_t left = sdk_left(cell->point), top = sdk_top(cell->point);
    return sdk_left(where) >= left && sdk_left(where) < left + sdk_width(cell->size) &&
           sdk_top(where) >= top && sdk_top(where) < top + sdk_height(cell->size);
}

static uint32_t rect_total(const JuiA11yRow *cell) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        count += draw->kind == jui_draw_rect && inside_cell_of(cell, draw->point) ? 1 : 0;
    }
    return count;
}

static bool frame_margins_ok(const JuiA11yRow *cell, const JuiDraw *frame) {
    uint32_t margin = jui_host_token(sdk_token_focus_width) + 2;
    uint32_t left = sdk_left(frame->point) + margin;
    uint32_t right = sdk_left(frame->point) + sdk_width(frame->size) - margin;
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind != jui_draw_text || !inside_cell_of(cell, draw->point)) {
            continue;
        }
        uint32_t text_left = sdk_left(draw->point), text_right = text_left + sdk_width(draw->size);
        if (text_left < left || text_right > right) {
            return false;
        }
    }
    return true;
}

static bool frame_clear(const JuiA11yRow *cell) {
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        uint32_t kind = draw->style & 255u;
        bool frame = draw->kind == jui_draw_rect && (kind == sdk_box_day || kind == sdk_box_day_warning) &&
                     inside_cell_of(cell, draw->point);
        if (frame && !frame_margins_ok(cell, draw)) {
            return false;
        }
    }
    return true;
}

static void start_boxes(const char *value, const char *today) {
    month_start_calendar(390, 100);
    month_setup_root(value, "2027-01", today);
    month_prop_number(month_days, 2);
}

static void check_true(ctest_t *test, bool condition) {
    CHECK(test, condition);
}

static void add_main_day(uint32_t slot, const char *day, const char *text) {
    month_add_entry(slot, (MonthEntry){day, text, 0, 0, 0, true, false});
}

static void add_toned_main(uint32_t slot, const char *day, const char *text, const char *tone) {
    month_add_entry(slot, (MonthEntry){day, text, 0, 0, tone, true, false});
}

static void add_side_day(uint32_t slot, const char *day, const char *text, const char *tone) {
    month_add_entry(slot, (MonthEntry){day, text, 0, 0, tone, false, false});
}

static const MonthEntry big_entries[] = {
    {"2027-01-01", "A", 0, 0, 0, true, false},
    {"2027-01-02", "B", 0, 0, 0, true, false},
    {"2027-01-04", "D", 0, 0, 0, false, false},
    {"2027-01-08", "H", 0, 0, 0, true, false},
    {"2027-01-09", "I", 0, 0, "warning", true, false},
    {"2027-01-11", "K", 0, 0, 0, false, false},
    {"2027-01-13", "M", 0, 0, "warning", false, false},
    {"2027-01-15", "O", 0, 0, 0, true, false},
    {"2027-01-16", "P", 0, 0, "warning", true, false},
    {"2027-01-18", "R", 0, 0, 0, false, false},
    {"2027-01-22", "V", 0, 0, 0, true, false},
    {"2027-01-23", "W", 0, 0, 0, true, false},
    {"2027-01-25", "Y", 0, 0, 0, false, false},
    {"2027-01-29", "B", 0, 0, 0, true, false},
    {"2027-01-30", "C", 0, 0, 0, true, false},
};

static void start_big_boxes(void) {
    month_start_calendar(320, 200);
    month_setup_root("2027-01-09", "2027-01", "2027-01-08");
    month_prop_number(month_days, 2);
    for (uint32_t i = 0; i < sizeof big_entries / sizeof big_entries[0]; i++) {
        month_add_entry(i + 1, big_entries[i]);
    }
    month_attach_children();
}

static void past_is_filled_today_and_next_are_framed(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    add_main_day(1, "2027-01-15", "Earlier");
    add_main_day(2, "2027-01-16", "Today");
    add_main_day(3, "2027-01-17", "Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day15 = month_cell_at(3, 5);
    const JuiA11yRow *day16 = month_cell_at(3, 6);
    const JuiA11yRow *day17 = month_cell_at(3, 7);
    check_true(test, day15 != 0 && rect_total(day15) == 1 && month_has_rect(day15, sdk_box_placeholder) && !framed(day15));
    check_true(test, day16 != 0 && rect_total(day16) == 1 && month_has_rect(day16, sdk_box_day) && !month_has_rect(day16, sdk_box_placeholder));
    check_true(test, day17 != 0 && rect_total(day17) == 1 && month_has_rect(day17, sdk_box_day) && !month_has_rect(day17, sdk_box_placeholder));
    CHECK_EQ_U64(test, month_style_of(day16, "16"), sdk_style_strong);
    CHECK_EQ_U64(test, month_style_of(day17, "17"), sdk_style_strong);
    CHECK_EQ_U64(test, month_style_of(day15, "15"), sdk_style_body);
    month_use_root();
    month_prop_text(month_today, "2027-01-17");
    jui_engine_frame(&month_engine);
    day16 = month_cell_at(3, 6);
    check_true(test, day16 != 0 && rect_total(day16) == 1 && month_has_rect(day16, sdk_box_placeholder) && !framed(day16));
    CHECK_EQ_U64(test, month_style_of(day16, "16"), sdk_style_body);
}

static void warning_frames_and_colours_only_from_today(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    add_main_day(1, "2027-01-22", "Plain");
    add_side_day(2, "2027-01-22", "Check", "warning");
    add_toned_main(3, "2027-01-08", "Past", "warning");
    add_toned_main(4, "2027-01-23", "Fault", "error");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    const JuiA11yRow *day8 = month_cell_at(2, 5);
    const JuiA11yRow *day23 = month_cell_at(4, 6);
    check_true(test, day22 != 0 && rect_total(day22) == 1 && warning_framed(day22) && !month_has_rect(day22, sdk_box_day));
    check_true(test, day23 != 0 && rect_total(day23) == 1 && month_has_rect(day23, error_frame_style()) && !warning_framed(day23));
    check_true(test, day23 != 0 && month_tone_of(day23, "23") == sdk_tone_error && month_style_of(day23, "23") == sdk_style_strong);
    check_true(test, month_cell_reads(4, 6, "Saturday 23 January, Fault, trouble"));
    check_true(test, month_tone_of(day22, "22") == sdk_tone_warning && month_style_of(day22, "22") == sdk_style_strong);
    check_true(test, month_cell_reads(4, 5, "Friday 22 January, Plain, 1 needs you"));
    check_true(test, day8 != 0 && rect_total(day8) == 1 && month_has_rect(day8, sdk_box_placeholder));
    check_true(test, !framed(day8) && !month_has_rect(day8, sdk_box_selection));
    CHECK_EQ_U64(test, month_tone_of(day8, "8"), sdk_tone_plain);
    check_true(test, month_style_of(day8, "8") == sdk_style_body);
    check_true(test, month_cell_reads(2, 5, "Friday 8 January, Past, needs you"));
}

static void chosen_entry_is_solid_and_chosen_empty_is_outline(ctest_t *test) {
    start_boxes("2027-01-22", "2027-01-16");
    add_main_day(1, "2027-01-22", "Plain");
    add_side_day(2, "2027-01-22", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    check_true(test, day22 != 0 && month_rect_count(day22, sdk_box_button_primary) == 1);
    check_true(test, warning_framed(day22) && rect_total(day22) == 2);
    CHECK_EQ_U64(test, month_style_of(day22, "22"), sdk_style_inverse);
    start_boxes("2027-01-20", "2027-01-16");
    add_main_day(1, "2027-01-22", "Plain");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day20 = month_cell_at(4, 3);
    check_true(test, day20 != 0 && month_rect_count(day20, sdk_box_button_primary) == 4);
    check_true(test, !framed(day20) && !month_has_rect(day20, sdk_box_button) && !month_has_rect(day20, sdk_box_placeholder));
}

static void chosen_without_tone_and_with_error_tone(ctest_t *test) {
    start_boxes("2027-01-22", "2027-01-16");
    add_main_day(1, "2027-01-22", "Plain");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    check_true(test, day22 != 0 && month_rect_count(day22, sdk_box_button_primary) == 1 && !framed(day22) && rect_total(day22) == 1);
    CHECK_EQ_U64(test, month_style_of(day22, "22"), sdk_style_inverse);
    start_boxes("2027-01-23", "2027-01-16");
    add_toned_main(1, "2027-01-23", "Fault", "error");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day23 = month_cell_at(4, 6);
    check_true(test, day23 != 0 && month_rect_count(day23, sdk_box_button_primary) == 1);
    check_true(test, month_has_rect(day23, error_frame_style()) && !warning_framed(day23) && rect_total(day23) == 2);
    CHECK_EQ_U64(test, month_style_of(day23, "23"), sdk_style_inverse);
}

static void month_without_entries_keeps_heights_and_numbers_only(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    add_main_day(1, "2027-01-15", "Earlier");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *jan = month_cell_at(3, 5);
    check_true(test, jan != 0 && month_has_rect(jan, sdk_box_placeholder));
    uint32_t height = jan != 0 ? sdk_height(jan->size) : 0;
    start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_month, "2027-02");
    add_main_day(1, "2027-01-15", "Earlier");
    month_attach_children();
    jui_engine_frame(&month_engine);
    for (uint32_t row = 2; row <= 6; row++) {
        for (uint32_t col = 1; col <= 7; col++) {
            const JuiA11yRow *cell = month_cell_at(row, col);
            if (cell == 0) {
                continue;
            }
            CHECK_EQ_U64(test, sdk_height(cell->size), height);
            check_true(test, rect_total(cell) == 0 && !month_draw_inside(cell, jui_draw_stroke));
        }
    }
}

static void large_text_keeps_numbers_whole_and_boxes_apart(ctest_t *test) {
    month_start_calendar(320, 200);
    month_setup_root("2027-01-09", "2027-01", "2027-01-16");
    month_prop_number(month_days, 2);
    add_main_day(1, "2027-01-14", "A");
    add_main_day(2, "2027-01-15", "B");
    add_main_day(3, "2027-01-16", "C");
    add_main_day(4, "2027-01-17", "D");
    add_main_day(5, "2027-01-21", "E");
    add_main_day(6, "2027-01-22", "F");
    add_main_day(7, "2027-01-23", "G");
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, !month_draw_contains("+") && !month_draw_contains(" more"));
    for (uint32_t row = 2; row <= 6; row++) {
        for (uint32_t col = 1; col <= 7; col++) {
            const JuiA11yRow *cell = month_cell_at(row, col);
            if (cell != 0) {
                check_true(test, month_text_fits(cell) && !month_has_icon(cell) && frame_clear(cell));
            }
        }
    }
    const JuiA11yRow *past = month_cell_at(3, 5);
    const JuiA11yRow *future = month_cell_at(3, 6);
    check_true(test, past != 0 && rect_total(past) == 1 && month_has_rect(past, sdk_box_placeholder) && !framed(past));
    check_true(test, future != 0 && rect_total(future) == 1 && month_has_rect(future, sdk_box_day) && !month_has_rect(future, sdk_box_placeholder));
}

static const uint32_t look_themes[] = {JUI_THEME_ID_WORK, JUI_THEME_ID_WORK, JUI_THEME_ID_ANT, JUI_THEME_ID_MATERIAL};
static const uint32_t look_modes[] = {JUI_THEME_MODE_DARK, JUI_THEME_MODE_LIGHT, JUI_THEME_MODE_LIGHT, JUI_THEME_MODE_LIGHT};
static const uint32_t look_densities[] = {JUI_THEME_DENSITY_TOUCH, JUI_THEME_DENSITY_TOUCH, JUI_THEME_DENSITY_COMFORTABLE,
                                          JUI_THEME_DENSITY_TOUCH};

static bool load_fonts(void) {
    return jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len) &&
           jui_fonts_add(jui_font_noto_strong, noto_semibold_latin, (uint32_t)noto_semibold_latin_len) &&
           jui_fonts_add(jui_font_roboto_regular, roboto_regular_latin, (uint32_t)roboto_regular_latin_len) &&
           jui_fonts_add(jui_font_roboto_strong, roboto_medium_latin, (uint32_t)roboto_medium_latin_len);
}

static void numbers_never_touch_frames_at_large_text(ctest_t *test) {
    check_true(test, load_fonts());
    for (uint32_t look = 0; look < 4; look++) {
        start_big_boxes();
        check_true(test, jui_host_theme(look_themes[look], look_modes[look], look_densities[look]));
        jui_engine_frame(&month_engine);
        for (uint32_t row = 2; row <= 6; row++) {
            for (uint32_t column = 1; column <= 7; column++) {
                const JuiA11yRow *cell = month_cell_at(row, column);
                if (cell != 0) {
                    check_true(test, frame_clear(cell));
                }
            }
        }
    }
    jui_fonts_reset(NULL);
    check_true(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    check_true(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, 100));
}

static void disabled_entry_before_min_is_filled(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_least, "2027-01-10");
    add_main_day(1, "2027-01-08", "Early");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day8 = month_cell_at(2, 5);
    check_true(test, day8 != 0 && rect_total(day8) == 1 && month_has_rect(day8, sdk_box_placeholder) && !framed(day8));
    CHECK_EQ_U64(test, month_style_of(day8, "8"), sdk_style_placeholder);
}

static void disabled_day_frame_is_dimmed(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_most, "2027-01-18");
    add_main_day(1, "2027-01-22", "Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    check_true(test, day22 != 0 && rect_total(day22) == 1 && month_has_rect(day22, disabled_frame_style()));
    check_true(test, !month_has_rect(day22, sdk_box_day) && !month_has_rect(day22, sdk_box_day_warning));
    CHECK_EQ_U64(test, month_style_of(day22, "22"), sdk_style_placeholder);
}

static void unknown_days_word_is_signs(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_days, "weeks");
    add_main_day(1, "2027-01-22", "Plain");
    add_side_day(2, "2027-01-22", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    check_true(test, day22 != 0 && month_has_icon(day22));
    check_true(test, !framed(day22) && !month_has_rect(day22, sdk_box_placeholder));
    uint64_t unknown_digest = month_engine.frame.digest;
    start_boxes("2027-01-09", "2027-01-16");
    month_prop_number(month_days, 1);
    add_main_day(1, "2027-01-22", "Plain");
    add_side_day(2, "2027-01-22", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_engine.frame.digest, unknown_digest);
}

static void today_without_entry_keeps_its_pill(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    add_main_day(1, "2027-01-15", "Earlier");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day16 = month_cell_at(3, 6);
    check_true(test, day16 != 0 && rect_total(day16) == 0 && !framed(day16));
    CHECK_EQ_U64(test, month_style_of(day16, "16"), sdk_style_chosen);
    check_true(test, day16 != 0 && month_draw_inside(day16, jui_draw_stroke));
}

static void without_today_every_entry_is_to_come(ctest_t *test) {
    start_boxes("2027-01-09", 0);
    add_main_day(1, "2027-01-08", "Plain");
    add_side_day(2, "2027-01-08", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day8 = month_cell_at(2, 5);
    check_true(test, day8 != 0 && rect_total(day8) == 1 && warning_framed(day8) && !month_has_rect(day8, sdk_box_placeholder));
    CHECK_EQ_U64(test, month_tone_of(day8, "8"), sdk_tone_warning);
    CHECK_EQ_U64(test, month_style_of(day8, "8"), sdk_style_strong);
}

static void bound_max_changes_disabled_days(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_prop_bind(month_most, "/limit");
    month_data_text("/limit", "2027-01-11");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day12 = month_cell_at(3, 2);
    check_true(test, day12 != 0 && month_style_of(day12, "12") == sdk_style_placeholder);
    month_data_text("/limit", "2027-01-20");
    jui_engine_frame(&month_engine);
    day12 = month_cell_at(3, 2);
    check_true(test, day12 != 0 && month_style_of(day12, "12") == sdk_style_body);
}

static void the_week_columns_carry_the_boxes(ctest_t *test) {
    start_boxes("2027-01-09", "2027-01-16");
    month_prop_number(month_first_day, 7);
    add_main_day(1, "2027-01-15", "Earlier");
    add_main_day(2, "2027-01-16", "Today");
    add_main_day(3, "2027-01-17", "Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *friday = month_cell_at(3, 6);
    const JuiA11yRow *saturday = month_cell_at(3, 7);
    const JuiA11yRow *sunday = month_cell_at(4, 1);
    check_true(test, friday != 0 && rect_total(friday) == 1 && month_has_rect(friday, sdk_box_placeholder) && !framed(friday));
    check_true(test, saturday != 0 && framed(saturday));
    check_true(test, sunday != 0 && framed(sunday));
    CHECK_EQ_U64(test, month_style_of(sunday, "17"), sdk_style_strong);
}

static void check_work_contrast(ctest_t *test, uint32_t mode, uint32_t contrast) {
    check_true(test, jui_host_theme(JUI_THEME_ID_WORK, mode, JUI_THEME_DENSITY_COMFORTABLE));
    check_true(test, jui_host_preferences(mode, contrast, 0, 100));
    uint32_t card = jui_host_token(sdk_token_color_container);
    uint32_t text = jui_host_token(sdk_token_color_text);
    uint32_t warning = jui_host_token(sdk_token_color_warning_text);
    uint32_t error = jui_host_token(sdk_token_color_error);
    uint32_t filling = blended_over(jui_host_token(sdk_token_color_fill_hover), card);
    uint32_t fill_ratio = contrast_hundredths(filling, card);
    check_true(test, contrast_hundredths(text, card) >= 300 && contrast_hundredths(warning, card) >= 300 && contrast_hundredths(error, card) >= 300);
    check_true(test, contrast_hundredths(text, card) >= 450 && contrast_hundredths(warning, card) >= 450 && contrast_hundredths(error, card) >= 450);
    if (fill_ratio < 115) {
        printf("boxes: work %s %s filling %u.%02u:1, under 1.15:1\n", mode == 0 ? "light" : "dark", contrast == 0 ? "normal" : "high",
               fill_ratio / 100, fill_ratio % 100);
    }
    check_true(test, fill_ratio >= 100);
}

static void work_contrast_reaches(ctest_t *test) {
    for (uint32_t mode = 0; mode < JUI_THEME_MODE_COUNT; mode++) {
        for (uint32_t contrast = 0; contrast < JUI_THEME_CONTRAST_COUNT; contrast++) {
            check_work_contrast(test, mode, contrast);
        }
    }
    check_true(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    check_true(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, 100));
}

static void chosen_day_alone_in_box_list(ctest_t *test) {
    start_boxes("2027-01-22", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-22", "Low Field", "18:00", 0, 0, true, true});
    month_add_entry(2, (MonthEntry){"2027-01-22", "Lamp Parade", "20:00", 0, 0, false, true});
    month_add_entry(3, (MonthEntry){"2027-01-23", "Orchid Hall", "19:00", 0, 0, true, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Friday 22 January"));
    check_true(test, month_draw_contains("Low Field") && month_draw_contains("Lamp Parade"));
    check_true(test, !month_draw_contains("Orchid Hall") && !month_draw_contains("Saturday 23 January"));
    CHECK_EQ_U64(test, month_engine.frame.target_count, 3);
    month_data_text("/day", "2027-01-23");
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Saturday 23 January") && month_draw_contains("Orchid Hall"));
    check_true(test, !month_draw_contains("Low Field") && !month_draw_contains("Lamp Parade"));
    CHECK_EQ_U64(test, month_engine.frame.target_count, 2);
    month_set_device(records_device_browser);
    month_send_named(records_named_tab);
    CHECK_EQ_U64(test, month_focused_node(), month_node_of(0));
    month_send_named(records_named_tab);
    uint32_t entry = month_focused_node();
    check_true(test, entry != month_node_of(0) && entry != jui_row_none);
    month_send_named(records_named_tab);
    CHECK_EQ_U64(test, month_focused_node(), jui_row_none);
}

static void chosen_day_without_entry_has_heading_and_empty(ctest_t *test) {
    start_boxes("2027-01-20", "2027-01-16");
    month_prop_text(month_empty_text, "Nothing here");
    add_main_day(1, "2027-01-22", "Plain");
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Wednesday 20 January"));
    check_true(test, month_draw_contains("Nothing here") && !month_draw_contains("Plain"));
}

static void month_arrow_uses_that_month_when_chosen_elsewhere(ctest_t *test) {
    start_boxes("2027-01-22", "2027-01-16");
    add_main_day(1, "2027-01-22", "Low Field");
    add_main_day(2, "2027-02-08", "February First");
    add_main_day(3, "2027-02-12", "February Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Friday 22 January") && month_draw_contains("Low Field"));
    month_send_named(records_named_tab);
    month_send_named(records_named_page_down);
    check_true(test, month_draw_contains("Monday 8 February") && month_draw_contains("February First"));
    check_true(test, !month_draw_contains("February Later") && !month_draw_contains("Low Field"));
    month_send_named(records_named_page_up);
    check_true(test, month_draw_contains("Friday 22 January") && month_draw_contains("Low Field"));
}

static void chosen_day_rows_main_first_then_time(ctest_t *test) {
    start_boxes("2027-01-22", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-22", "Late", "20:00", 0, 0, false, false});
    month_add_entry(2, (MonthEntry){"2027-01-22", "Main", "18:00", 0, 0, true, false});
    month_add_entry(3, (MonthEntry){"2027-01-22", "Early", "09:00", 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    uint32_t main = month_top_of("Main"), early = month_top_of("Early"), late = month_top_of("Late");
    check_true(test, main > 0 && main < early && early < late);
}

static void hidden_focused_entry_returns_focus_to_grid(ctest_t *test) {
    start_boxes("2027-01-22", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-22", "Low Field", "18:00", 0, 0, true, true});
    month_add_entry(2, (MonthEntry){"2027-01-23", "Orchid Hall", "19:00", 0, 0, true, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
    month_send_named(records_named_tab);
    CHECK_EQ_U64(test, month_focused_node(), month_node_of(0));
    month_send_named(records_named_tab);
    uint32_t entry = month_focused_node();
    check_true(test, entry != jui_row_none && entry != month_node_of(0));
    month_data_text("/day", "2027-01-23");
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_focused_node(), month_node_of(0));
    check_true(test, month_engine.focus.row != jui_row_none);
}

static bool no_ellipsis(JuiBytes words) {
    for (uint32_t i = 0; i + 2 < words.length; i++) {
        if (words.bytes[i] == 0xE2 && words.bytes[i + 1] == 0x80 && words.bytes[i + 2] == 0xA6) {
            return false;
        }
    }
    return true;
}

static bool text_draws_fit(uint32_t room) {
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        if (draw->kind != jui_draw_text) {
            continue;
        }
        bool inside = sdk_left(draw->point) >= 0 && sdk_left(draw->point) + sdk_width(draw->size) <= room;
        if (!inside || !no_ellipsis(jui_frame_words(&month_engine.frame, draw))) {
            return false;
        }
    }
    return true;
}

static void large_text_box_list_keeps_words_whole(ctest_t *test) {
    month_start_calendar(320, 200);
    month_setup_root("2027-01-22", "2027-01", "2027-01-16");
    month_prop_number(month_days, 2);
    month_add_entry(1, (MonthEntry){"2027-01-22", "Lamplight Parade Gathering", "20:00", "Needs a yes", "warning", true, false});
    month_add_entry(2, (MonthEntry){"2027-01-23", "Other Day", "19:00", 0, 0, true, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Lamplight Parade Gathering"));
    check_true(test, month_draw_contains("Needs a yes"));
    check_true(test, !month_draw_contains("Other Day"));
    check_true(test, text_draws_fit(320));
    uint32_t entry = month_node_of(1);
    check_true(test, entry != jui_row_none && sdk_height(month_engine.frame.size[entry]) > sdk_token(sdk_token_line_height_body));
}

static void box_list_height_follows_the_day_not_the_grid(ctest_t *test) {
    start_boxes("2027-01-22", "2027-01-16");
    add_main_day(1, "2027-01-22", "Low Field");
    add_side_day(2, "2027-01-22", "Lamp Parade", 0);
    add_main_day(3, "2027-01-23", "Orchid Hall");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    SdkPoint point = day22 != 0 ? day22->point : 0;
    SdkSize size = day22 != 0 ? day22->size : 0;
    uint32_t second = month_node_of(2);
    uint32_t bottom22 = sdk_top(month_engine.frame.point[second]) + sdk_height(month_engine.frame.size[second]);
    month_data_text("/day", "2027-01-23");
    jui_engine_frame(&month_engine);
    const JuiA11yRow *after = month_cell_at(4, 5);
    uint32_t only = month_node_of(3);
    uint32_t bottom23 = sdk_top(month_engine.frame.point[only]) + sdk_height(month_engine.frame.size[only]);
    CHECK(test, after != 0 && after->point == point && after->size == size);
    CHECK(test, bottom22 > bottom23);
}

static void no_chosen_day_lists_today_in_shown_month(ctest_t *test) {
    start_boxes("", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-05", "Fifth", 0, 0, 0, true, false});
    month_add_entry(2, (MonthEntry){"2027-01-16", "Today Entry", 0, 0, 0, true, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Saturday 16 January") && month_draw_contains("Today Entry"));
    check_true(test, !month_draw_contains("Fifth"));
}

static void no_chosen_day_elsewhere_lists_first_entry_day(ctest_t *test) {
    start_boxes("", "2027-02-16");
    add_main_day(1, "2027-01-12", "Twelfth");
    add_main_day(2, "2027-01-05", "Fifth");
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Tuesday 5 January") && month_draw_contains("Fifth"));
    check_true(test, !month_draw_contains("Twelfth"));
}

static void month_without_entries_shows_empty_without_day_heading(ctest_t *test) {
    start_boxes("", "2027-02-16");
    month_prop_text(month_empty_text, "Nothing here");
    month_attach_children();
    jui_engine_frame(&month_engine);
    check_true(test, month_draw_contains("Nothing here"));
    uint32_t headings = 0;
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        bool day_words = draw->kind == jui_draw_text && month_has_bytes(jui_frame_words(&month_engine.frame, draw), " January");
        headings += day_words ? 1 : 0;
    }
    CHECK_EQ_U64(test, headings, 0);
}

CTEST_SUITE("boxes",
            { "past_is_filled_today_and_next_are_framed", past_is_filled_today_and_next_are_framed },
            { "warning_frames_and_colours_only_from_today", warning_frames_and_colours_only_from_today },
            { "chosen_entry_is_solid_and_chosen_empty_is_outline", chosen_entry_is_solid_and_chosen_empty_is_outline },
            { "chosen_without_tone_and_with_error_tone", chosen_without_tone_and_with_error_tone },
            { "month_without_entries_keeps_heights_and_numbers_only", month_without_entries_keeps_heights_and_numbers_only },
            { "large_text_keeps_numbers_whole_and_boxes_apart", large_text_keeps_numbers_whole_and_boxes_apart },
            { "numbers_never_touch_frames_at_large_text", numbers_never_touch_frames_at_large_text },
            { "disabled_entry_before_min_is_filled", disabled_entry_before_min_is_filled },
            { "disabled_day_frame_is_dimmed", disabled_day_frame_is_dimmed },
            { "unknown_days_word_is_signs", unknown_days_word_is_signs },
            { "today_without_entry_keeps_its_pill", today_without_entry_keeps_its_pill },
            { "without_today_every_entry_is_to_come", without_today_every_entry_is_to_come },
            { "bound_max_changes_disabled_days", bound_max_changes_disabled_days },
            { "the_week_columns_carry_the_boxes", the_week_columns_carry_the_boxes },
            { "work_contrast_reaches", work_contrast_reaches },
            { "chosen_day_alone_in_box_list", chosen_day_alone_in_box_list },
            { "chosen_day_without_entry_has_heading_and_empty", chosen_day_without_entry_has_heading_and_empty },
            { "month_arrow_uses_that_month_when_chosen_elsewhere", month_arrow_uses_that_month_when_chosen_elsewhere },
            { "chosen_day_rows_main_first_then_time", chosen_day_rows_main_first_then_time },
            { "hidden_focused_entry_returns_focus_to_grid", hidden_focused_entry_returns_focus_to_grid },
            { "large_text_box_list_keeps_words_whole", large_text_box_list_keeps_words_whole },
            { "box_list_height_follows_the_day_not_the_grid", box_list_height_follows_the_day_not_the_grid },
            { "no_chosen_day_lists_today_in_shown_month", no_chosen_day_lists_today_in_shown_month },
            { "no_chosen_day_elsewhere_lists_first_entry_day", no_chosen_day_elsewhere_lists_first_entry_day },
            { "month_without_entries_shows_empty_without_day_heading", month_without_entries_shows_empty_without_day_heading })
