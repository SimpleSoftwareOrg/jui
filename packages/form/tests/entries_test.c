#include "ctest/ctest.h"
#include "month_kit.h"

enum {
    cell_cap = 32, decimal_base = 10, test_days = 31, test_entries = 60, wide_columns = 7, wide_factor = 8
};

typedef struct {
    uint32_t row; uint32_t column; SdkPoint point; SdkSize size;
} CellBox;

static void check_wide_heights(ctest_t *test) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell) {
            height = height == 0 ? sdk_height(entry->size) : height;
            CHECK_EQ_U64(test, sdk_height(entry->size), height);
        }
    }
    CHECK(test, height > 0);
}

static void a11y_names_and_order(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", "2027-01-09");
    month_add_entry(1, (MonthEntry){"2027-01-09", "Doors 21:00", "12:00", "Needs a yes", "warning", false, true});
    month_add_entry(2, (MonthEntry){"2027-01-09", "Northern Lights", "22:00", "Night", 0, true, true});
    month_add_entry(3, (MonthEntry){"2027-01-09", "Line-up", "18:00", "Needs a yes", "warning", false, false});
    month_add_entry(4, (MonthEntry){"2027-01-09", "Story", "20:00", "Planned", 0, false, false});
    month_add_entry(5, (MonthEntry){"2027-01-09", "Recap", "21:00", "Draft", 0, false, false});
    month_add_entry(6, (MonthEntry){"2027-01-11", "Weekly round-up", "20:00", "Planned", 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_cell_reads(2, 6, "Saturday 9 January, today, Northern Lights, 2 Needs a yes, 2 more"));
    CHECK(test, month_cell_reads(3, 1, "Monday 11 January, 1 more"));
    CHECK_EQ_U64(test, month_engine.frame.a11y_count, 7);
    CHECK(test, month_entry_reads(1, sdk_role_button, "22:00, Northern Lights, Night"));
    CHECK(test, month_entry_reads(2, sdk_role_button, 0));
    CHECK(test, month_entry_reads(3, sdk_role_text, 0));
}

static void main_first_two_main_and_plus_n(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", "Broken", "10:00", 0, "error", false, false});
    month_add_entry(2, (MonthEntry){"2027-01-09", "First Main", "22:00", "Night", 0, true, false});
    month_add_entry(3, (MonthEntry){"2027-01-09", "Second Main", "23:00", "Late", 0, true, false});
    month_add_entry(4, (MonthEntry){"2027-01-09", "Warn", "12:00", 0, "warning", false, false});
    month_add_entry(5, (MonthEntry){"2027-01-09", "Other", "14:00", "Ok", 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_draw_contains("+3"));
    const JuiA11yRow *day9 = month_cell_at(2, 6);
    CHECK(test, day9 != 0 && month_draw_inside(day9, jui_draw_stroke) && month_draw_inside(day9, jui_draw_icon));
    CHECK(test, month_cell_reads(2, 6, "Saturday 9 January, First Main, 1 trouble, 1 needs you, 2 more"));
    CHECK_EQ_U64(test, month_engine.frame.a11y_count, 6);
}

static void today_marks_only_in_shown_month(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", "2027-01-08");
    month_add_entry(1, (MonthEntry){"2027-01-09", "Night", "22:00", 0, 0, true, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_cell_reads(2, 5, "Friday 8 January, today"));
    CHECK(test, month_cell_at(2, 5) != 0 && month_draw_inside(month_cell_at(2, 5), jui_draw_stroke));
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", "2027-02-08");
    month_add_entry(1, (MonthEntry){"2027-01-09", "Night", "22:00", 0, 0, true, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_cell_at(2, 5) != 0 && !month_draw_inside(month_cell_at(2, 5), jui_draw_stroke));
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_cell_at(2, 5) != 0 && !month_draw_inside(month_cell_at(2, 5), jui_draw_stroke));
}

static void counts_when_three_signs_do_not_fit(ctest_t *test) {
    month_start_calendar(320, 200);
    month_setup_root("2027-01-09", "2027-01", "2027-01-08");
    month_add_entry(1, (MonthEntry){"2027-01-09", "One", 0, 0, 0, true, false});
    month_add_entry(2, (MonthEntry){"2027-01-09", "Two", 0, 0, "warning", false, false});
    month_add_entry(3, (MonthEntry){"2027-01-09", "Three", 0, 0, "warning", false, false});
    month_add_entry(4, (MonthEntry){"2027-01-09", "Four", 0, 0, 0, false, false});
    month_add_entry(5, (MonthEntry){"2027-01-09", "Five", 0, 0, 0, false, false});
    month_add_entry(6, (MonthEntry){"2027-01-11", "Plain", 0, 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_draw_contains("5!") && month_draw_contains("1") && !month_draw_contains("+3"));
    CHECK_EQ_U64(test, month_engine.frame.a11y_count, 7);
}

static CellBox saved_cells[cell_cap];

static uint32_t save_cells(CellBox *out) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count && count < cell_cap; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell) {
            out[count++] = (CellBox){entry->row, entry->column, entry->point, entry->size};
        }
    }
    return count;
}

static void tap_keeps_cells_and_updates_list(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_prop_text(month_empty_text, "Nothing here");
    month_add_entry(1, (MonthEntry){"2027-01-09", "Night", "22:00", "Night", 0, true, true});
    month_add_entry(2, (MonthEntry){"2027-01-11", "Post", "10:00", "Draft", 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    uint32_t count = save_cells(saved_cells);
    const JuiA11yRow *day10 = month_cell_at(2, 7);
    CHECK(test, day10 != 0);
    if (day10 != 0) { month_tap_point(sdk_left(day10->point) + sdk_width(day10->size) / 2, sdk_top(day10->point) + sdk_height(day10->size) / 2); }
    CHECK(test, month_draw_contains("Nothing here"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    for (uint32_t i = 0; i < count; i++) {
        const JuiA11yRow *after = month_cell_at(saved_cells[i].row, saved_cells[i].column);
        CHECK(test, after != 0 && after->point == saved_cells[i].point && after->size == saved_cells[i].size);
    }
}

static void entry_action_only_and_non_action_not_target(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", "Acts", "10:00", "Go", 0, true, true});
    month_add_entry(2, (MonthEntry){"2027-01-09", "Quiet", "11:00", "Read", 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_engine.frame.target_count, 2);
    jui_engine_outbox_clear(&month_engine);
    const JuiTarget *target = month_engine.frame.target_count >= 2 ? &month_engine.frame.targets[1] : 0;
    CHECK(test, target != 0);
    if (target != 0) {
        month_tap_point(sdk_left(target->rect.point) + sdk_width(target->rect.size) / 2, sdk_top(target->rect.point) + sdk_height(target->rect.size) / 2);
    }
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    CHECK(test, month_has_bytes(jui_engine_outbox(&month_engine), "e01"));
}

static void wide_narrow_bound_and_more(ctest_t *test) {
    month_start_calendar(800, 100);
    uint32_t bound = sdk_token(sdk_token_font_size_body) * wide_factor * wide_columns;
    month_set_viewport(bound - 1, 900, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", "One", 0, 0, 0, true, false});
    month_add_entry(2, (MonthEntry){"2027-01-09", "Two", 0, 0, "warning", false, false});
    month_add_entry(3, (MonthEntry){"2027-01-09", "Three", 0, 0, 0, false, false});
    month_add_entry(4, (MonthEntry){"2027-01-09", "Four", 0, 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_draw_contains("+2") && !month_draw_contains("2 more"));
    month_set_viewport(bound, 900, 100);
    jui_engine_frame(&month_engine);
    CHECK(test, month_draw_contains("2 more") && !month_draw_contains("+2"));
    CHECK_EQ_U64(test, month_engine.frame.a11y_count, 3);
    check_wide_heights(test);
}

static void invalid_day_and_sixty_entries(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-01", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"bad-date", "Nope", 0, 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, jui_component_noted(&month_engine.tables, jui_component_row(&month_engine.tables, 0), jui_note_unshown_told));
    CHECK(test, jui_component_noted(&month_engine.tables, jui_component_row(&month_engine.tables, 1), jui_note_unshown));
    month_start_calendar(390, 100);
    month_setup_root("2027-01-01", "2027-01", 0);
    for (uint32_t i = 0; i < test_entries; i++) {
        uint32_t number = i % test_days + 1;
        char day[12] = {'2', '0', '2', '7', '-', '0', '1', '-', (char)('0' + number / decimal_base), (char)('0' + number % decimal_base), 0};
        month_add_entry(i + 1, (MonthEntry){day, "Item", "10:00", "Ok", 0, i < test_days, false});
    }
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_engine.frame.a11y_count, test_entries + 1);
}

static void without_children_and_day_change_refreshes(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    jui_engine_frame(&month_engine);
    CHECK(test, month_cell_reads(2, 6, "2027-01-09"));
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_data_text("/entry_day", "2027-01-09");
    month_add_component(1, month_entry_type, "e01");
    month_prop_bind(month_entry_day, "/entry_day");
    month_prop_text(month_entry_text, "Moved");
    month_attach(1);
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_has_bytes(month_row_name(month_cell_at(2, 6)), "1 more"));
    month_data_text("/entry_day", "2027-01-12");
    jui_engine_frame(&month_engine);
    CHECK(test, !month_has_bytes(month_row_name(month_cell_at(2, 6)), "1 more") && month_has_bytes(month_row_name(month_cell_at(3, 2)), "1 more"));
}

CTEST_SUITE("entries",
            { "a11y_names_and_order", a11y_names_and_order },
            { "main_first_two_main_and_plus_n", main_first_two_main_and_plus_n },
            { "today_marks_only_in_shown_month", today_marks_only_in_shown_month },
            { "counts_when_three_signs_do_not_fit", counts_when_three_signs_do_not_fit },
            { "tap_keeps_cells_and_updates_list", tap_keeps_cells_and_updates_list },
            { "entry_action_only_and_non_action_not_target", entry_action_only_and_non_action_not_target },
            { "wide_narrow_bound_and_more", wide_narrow_bound_and_more },
            { "invalid_day_and_sixty_entries", invalid_day_and_sixty_entries },
            { "without_children_and_day_change_refreshes", without_children_and_day_change_refreshes })
