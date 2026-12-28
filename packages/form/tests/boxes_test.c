#include "ctest/ctest.h"
#include "month_kit.h"

#include "core/host/host.h"
#include "theme/theme_axes.h"

static void boxes_expect(ctest_t *test, bool condition) {
    CHECK(test, condition);
}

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

static bool only_box(const JuiA11yRow *cell, uint32_t style) {
    return cell != 0 && rect_total(cell) == 1 && month_has_rect(cell, style);
}

static bool all_frames_clear(void) {
    bool clear = true;
    for (uint32_t slot = 0; slot < 35; slot++) {
        const JuiA11yRow *cell = month_cell_at(slot / 7 + 2, slot % 7 + 1);
        clear = clear && (cell == 0 || frame_clear(cell));
    }
    return clear;
}

static bool all_texts_fit(void) {
    bool fit = true;
    for (uint32_t slot = 0; slot < 35; slot++) {
        const JuiA11yRow *cell = month_cell_at(slot / 7 + 2, slot % 7 + 1);
        fit = fit && (cell == 0 || (month_text_fits(cell) && !month_has_icon(cell)));
    }
    return fit;
}

static void add_toned_main(uint32_t slot, const char *day, const char *text, const char *tone) {
    month_add_entry(slot, (MonthEntry){day, text, 0, 0, tone, true, false});
}

static void past_is_filled_today_and_next_are_framed(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_add_main(1, "2027-01-15", "Earlier");
    month_add_main(2, "2027-01-16", "Today");
    month_add_main(3, "2027-01-17", "Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day15 = month_cell_at(3, 5);
    const JuiA11yRow *day16 = month_cell_at(3, 6);
    const JuiA11yRow *day17 = month_cell_at(3, 7);
    boxes_expect(test, only_box(day15, sdk_box_placeholder));
    boxes_expect(test, only_box(day16, sdk_box_day));
    boxes_expect(test, only_box(day17, sdk_box_day));
    CHECK_EQ_U64(test, month_style_of(day16, "16"), sdk_style_strong);
    CHECK_EQ_U64(test, month_style_of(day17, "17"), sdk_style_strong);
    CHECK_EQ_U64(test, month_style_of(day15, "15"), sdk_style_body);
    month_use_root();
    month_prop_text(month_today, "2027-01-17");
    jui_engine_frame(&month_engine);
    day16 = month_cell_at(3, 6);
    boxes_expect(test, only_box(day16, sdk_box_placeholder));
    CHECK_EQ_U64(test, month_style_of(day16, "16"), sdk_style_body);
}

static void warning_frames_and_colours_only_from_today(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_add_main(1, "2027-01-22", "Plain");
    month_add_side(2, "2027-01-22", "Check", "warning");
    add_toned_main(3, "2027-01-08", "Past", "warning");
    add_toned_main(4, "2027-01-23", "Fault", "error");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    const JuiA11yRow *day8 = month_cell_at(2, 5);
    const JuiA11yRow *day23 = month_cell_at(4, 6);
    boxes_expect(test, only_box(day22, sdk_box_day_warning));
    boxes_expect(test, only_box(day23, error_frame_style()));
    boxes_expect(test, day23 != 0 && month_tone_of(day23, "23") == sdk_tone_error && month_style_of(day23, "23") == sdk_style_strong);
    boxes_expect(test, month_cell_reads(4, 6, "Saturday 23 January, Fault, trouble"));
    boxes_expect(test, month_tone_of(day22, "22") == sdk_tone_warning && month_style_of(day22, "22") == sdk_style_strong);
    boxes_expect(test, month_cell_reads(4, 5, "Friday 22 January, Plain, 1 needs you"));
    boxes_expect(test, only_box(day8, sdk_box_placeholder));
    boxes_expect(test, !framed(day8) && !month_has_rect(day8, sdk_box_selection));
    CHECK_EQ_U64(test, month_tone_of(day8, "8"), sdk_tone_plain);
    boxes_expect(test, month_style_of(day8, "8") == sdk_style_body);
    boxes_expect(test, month_cell_reads(2, 5, "Friday 8 January, Past, needs you"));
}

static void chosen_entry_is_solid_and_chosen_empty_is_outline(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_main(1, "2027-01-22", "Plain");
    month_add_side(2, "2027-01-22", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    boxes_expect(test, day22 != 0 && month_rect_count(day22, sdk_box_button_primary) == 1);
    boxes_expect(test, warning_framed(day22) && rect_total(day22) == 2);
    CHECK_EQ_U64(test, month_style_of(day22, "22"), sdk_style_inverse);
    month_start_boxes("2027-01-20", "2027-01-16");
    month_add_main(1, "2027-01-22", "Plain");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day20 = month_cell_at(4, 3);
    boxes_expect(test, day20 != 0 && month_rect_count(day20, sdk_box_button_primary) == 4);
    boxes_expect(test, !framed(day20) && !month_has_rect(day20, sdk_box_button) && !month_has_rect(day20, sdk_box_placeholder));
}

static void chosen_without_tone_and_with_error_tone(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_main(1, "2027-01-22", "Plain");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    boxes_expect(test, day22 != 0 && month_rect_count(day22, sdk_box_button_primary) == 1 && !framed(day22) && rect_total(day22) == 1);
    CHECK_EQ_U64(test, month_style_of(day22, "22"), sdk_style_inverse);
    month_start_boxes("2027-01-23", "2027-01-16");
    add_toned_main(1, "2027-01-23", "Fault", "error");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day23 = month_cell_at(4, 6);
    boxes_expect(test, day23 != 0 && month_rect_count(day23, sdk_box_button_primary) == 1);
    boxes_expect(test, month_has_rect(day23, error_frame_style()) && !warning_framed(day23) && rect_total(day23) == 2);
    CHECK_EQ_U64(test, month_style_of(day23, "23"), sdk_style_inverse);
}

static void month_without_entries_keeps_heights_and_numbers_only(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_add_main(1, "2027-01-15", "Earlier");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *jan = month_cell_at(3, 5);
    boxes_expect(test, jan != 0 && month_has_rect(jan, sdk_box_placeholder));
    uint32_t height = jan != 0 ? sdk_height(jan->size) : 0;
    month_start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_month, "2027-02");
    month_add_main(1, "2027-01-15", "Earlier");
    month_attach_children();
    jui_engine_frame(&month_engine);
    for (uint32_t row = 2; row <= 6; row++) {
        for (uint32_t col = 1; col <= 7; col++) {
            const JuiA11yRow *cell = month_cell_at(row, col);
            if (cell == 0) {
                continue;
            }
            CHECK_EQ_U64(test, sdk_height(cell->size), height);
            boxes_expect(test, rect_total(cell) == 0 && !month_draw_inside(cell, jui_draw_stroke));
        }
    }
}

static void large_text_keeps_numbers_whole_and_boxes_apart(ctest_t *test) {
    month_start_calendar(320, 200);
    month_setup_root("2027-01-09", "2027-01", "2027-01-16");
    month_prop_number(month_days, 2);
    month_add_main(1, "2027-01-14", "A");
    month_add_main(2, "2027-01-15", "B");
    month_add_main(3, "2027-01-16", "C");
    month_add_main(4, "2027-01-17", "D");
    month_add_main(5, "2027-01-21", "E");
    month_add_main(6, "2027-01-22", "F");
    month_add_main(7, "2027-01-23", "G");
    month_attach_children();
    jui_engine_frame(&month_engine);
    boxes_expect(test, !month_draw_contains("+") && !month_draw_contains(" more"));
    boxes_expect(test, all_texts_fit());
    boxes_expect(test, all_frames_clear());
    const JuiA11yRow *past = month_cell_at(3, 5);
    const JuiA11yRow *future = month_cell_at(3, 6);
    boxes_expect(test, only_box(past, sdk_box_placeholder));
    boxes_expect(test, only_box(future, sdk_box_day));
}

static void disabled_entry_before_min_is_filled(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_least, "2027-01-10");
    month_add_main(1, "2027-01-08", "Early");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day8 = month_cell_at(2, 5);
    boxes_expect(test, only_box(day8, sdk_box_placeholder));
    CHECK_EQ_U64(test, month_style_of(day8, "8"), sdk_style_placeholder);
}

static void disabled_day_frame_is_dimmed(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_most, "2027-01-18");
    month_add_main(1, "2027-01-22", "Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    boxes_expect(test, only_box(day22, disabled_frame_style()));
    boxes_expect(test, !month_has_rect(day22, sdk_box_day) && !month_has_rect(day22, sdk_box_day_warning));
    CHECK_EQ_U64(test, month_style_of(day22, "22"), sdk_style_placeholder);
}

static void unknown_days_word_is_signs(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_prop_text(month_days, "weeks");
    month_add_main(1, "2027-01-22", "Plain");
    month_add_side(2, "2027-01-22", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day22 = month_cell_at(4, 5);
    boxes_expect(test, day22 != 0 && month_has_icon(day22));
    boxes_expect(test, !framed(day22) && !month_has_rect(day22, sdk_box_placeholder));
    uint64_t unknown_digest = month_engine.frame.digest;
    month_start_boxes("2027-01-09", "2027-01-16");
    month_prop_number(month_days, 1);
    month_add_main(1, "2027-01-22", "Plain");
    month_add_side(2, "2027-01-22", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_engine.frame.digest, unknown_digest);
}

static void today_without_entry_keeps_its_pill(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_add_main(1, "2027-01-15", "Earlier");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day16 = month_cell_at(3, 6);
    boxes_expect(test, day16 != 0 && rect_total(day16) == 0 && !framed(day16));
    CHECK_EQ_U64(test, month_style_of(day16, "16"), sdk_style_chosen);
    boxes_expect(test, day16 != 0 && month_draw_inside(day16, jui_draw_stroke));
}

static void without_today_every_entry_is_to_come(ctest_t *test) {
    month_start_boxes("2027-01-09", 0);
    month_add_main(1, "2027-01-08", "Plain");
    month_add_side(2, "2027-01-08", "Check", "warning");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *day8 = month_cell_at(2, 5);
    boxes_expect(test, only_box(day8, sdk_box_day_warning));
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
    boxes_expect(test, day12 != 0 && month_style_of(day12, "12") == sdk_style_placeholder);
    month_data_text("/limit", "2027-01-20");
    jui_engine_frame(&month_engine);
    day12 = month_cell_at(3, 2);
    boxes_expect(test, day12 != 0 && month_style_of(day12, "12") == sdk_style_body);
}

static void the_week_columns_carry_the_boxes(ctest_t *test) {
    month_start_boxes("2027-01-09", "2027-01-16");
    month_prop_number(month_first_day, 7);
    month_add_main(1, "2027-01-15", "Earlier");
    month_add_main(2, "2027-01-16", "Today");
    month_add_main(3, "2027-01-17", "Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    const JuiA11yRow *friday = month_cell_at(3, 6);
    const JuiA11yRow *saturday = month_cell_at(3, 7);
    const JuiA11yRow *sunday = month_cell_at(4, 1);
    boxes_expect(test, only_box(friday, sdk_box_placeholder));
    boxes_expect(test, saturday != 0 && framed(saturday));
    boxes_expect(test, sunday != 0 && framed(sunday));
    CHECK_EQ_U64(test, month_style_of(sunday, "17"), sdk_style_strong);
}

static void check_work_contrast(ctest_t *test, uint32_t mode, uint32_t contrast) {
    boxes_expect(test, jui_host_theme(JUI_THEME_ID_WORK, mode, JUI_THEME_DENSITY_COMFORTABLE));
    boxes_expect(test, jui_host_preferences(mode, contrast, 0, 100));
    uint32_t card = jui_host_token(sdk_token_color_container);
    uint32_t text = jui_host_token(sdk_token_color_text);
    uint32_t warning = jui_host_token(sdk_token_color_warning_text);
    uint32_t error = jui_host_token(sdk_token_color_error);
    boxes_expect(test, contrast_hundredths(text, card) >= 450 && contrast_hundredths(warning, card) >= 450 && contrast_hundredths(error, card) >= 450);
}

static void work_contrast_reaches(ctest_t *test) {
    for (uint32_t mode = 0; mode < JUI_THEME_MODE_COUNT; mode++) {
        for (uint32_t contrast = 0; contrast < JUI_THEME_CONTRAST_COUNT; contrast++) {
            check_work_contrast(test, mode, contrast);
        }
    }
    boxes_expect(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    boxes_expect(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, 100));
}

CTEST_SUITE("boxes",
            { "past_is_filled_today_and_next_are_framed", past_is_filled_today_and_next_are_framed },
            { "warning_frames_and_colours_only_from_today", warning_frames_and_colours_only_from_today },
            { "chosen_entry_is_solid_and_chosen_empty_is_outline", chosen_entry_is_solid_and_chosen_empty_is_outline },
            { "chosen_without_tone_and_with_error_tone", chosen_without_tone_and_with_error_tone },
            { "month_without_entries_keeps_heights_and_numbers_only", month_without_entries_keeps_heights_and_numbers_only },
            { "large_text_keeps_numbers_whole_and_boxes_apart", large_text_keeps_numbers_whole_and_boxes_apart },
            { "disabled_entry_before_min_is_filled", disabled_entry_before_min_is_filled },
            { "disabled_day_frame_is_dimmed", disabled_day_frame_is_dimmed },
            { "unknown_days_word_is_signs", unknown_days_word_is_signs },
            { "today_without_entry_keeps_its_pill", today_without_entry_keeps_its_pill },
            { "without_today_every_entry_is_to_come", without_today_every_entry_is_to_come },
            { "bound_max_changes_disabled_days", bound_max_changes_disabled_days },
            { "the_week_columns_carry_the_boxes", the_week_columns_carry_the_boxes },
            { "work_contrast_reaches", work_contrast_reaches })
