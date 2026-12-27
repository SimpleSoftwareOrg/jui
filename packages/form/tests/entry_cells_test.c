#include "ctest/ctest.h"
#include "month_kit.h"

enum { many = 99, test_days = 31, decimal = 10 };

static void a_day_that_cannot_be_chosen_looks_so(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_prop_text(month_least, "2027-01-05");
    month_add_entry(1, (MonthEntry){"2027-01-09", "One", 0, 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_style_of(month_cell_at(1, 5), "1"), sdk_style_placeholder);
    CHECK_EQ_U64(test, month_style_of(month_cell_at(2, 2), "5"), sdk_style_body);
}

static void marks_stay_beside_today(ctest_t *test) {
    month_start_calendar(390, 100);
    month_data_list("/marks");
    month_data_text("/marks/0", "2027-01-12");
    month_setup_root("2027-01-09", "2027-01", 0);
    month_prop_bind(month_marked, "/marks");
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_draw_inside(month_cell_at(3, 2), jui_draw_rect));
    CHECK(test, !month_draw_inside(month_cell_at(3, 3), jui_draw_rect));
    month_start_calendar(390, 100);
    month_data_list("/marks");
    month_data_text("/marks/0", "2027-01-12");
    month_setup_root("2027-01-09", "2027-01", "2027-01-08");
    month_prop_bind(month_marked, "/marks");
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_draw_inside(month_cell_at(3, 2), jui_draw_rect));
    CHECK(test, !month_draw_inside(month_cell_at(3, 3), jui_draw_rect));
}

static void trouble_of_the_main_entry_is_told(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", "Night", 0, 0, "error", true, false});
    month_add_entry(2, (MonthEntry){"2027-01-11", "Late", 0, "Held", "warning", true, false});
    month_add_entry(3, (MonthEntry){"2027-01-12", "Fine", 0, "Ready", 0, true, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK(test, month_cell_reads(2, 6, "Saturday 9 January, Night, trouble"));
    CHECK(test, month_cell_reads(3, 1, "Monday 11 January, Late, Held"));
    CHECK(test, month_cell_reads(3, 2, "Tuesday 12 January, Fine"));
    CHECK(test, month_draw_inside(month_cell_at(2, 6), jui_draw_stroke) && month_draw_inside(month_cell_at(2, 6), jui_draw_icon));
    CHECK(test, !month_draw_inside(month_cell_at(3, 2), jui_draw_icon));
    CHECK(test, month_entry_reads(1, sdk_role_text, "Night, trouble"));
}

static void a_full_month_draws_all_in_sight(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-01", "2027-01", 0);
    for (uint32_t i = 0; i < many; i++) {
        uint32_t number = i % test_days + 1;
        char day[] = {'2', '0', '2', '7', '-', '0', '1', '-', (char)('0' + number / decimal), (char)('0' + number % decimal), 0};
        month_add_entry(i + 1, (MonthEntry){day, i == test_days * 2 ? "Third" : "Item", "10:00", "Ok", 0, false, false});
    }
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_engine.frame.refused, 0);
    CHECK_EQ_U64(test, month_engine.frame.a11y_count, many + 1);
    CHECK(test, month_draw_contains("Third"));
}

static void entries_of_another_month_do_not_count(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_add_entry(1, (MonthEntry){"2027-01-09", "Here", 0, 0, 0, false, false});
    month_add_entry(2, (MonthEntry){"2027-02-09", "Later", 0, 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_engine.frame.a11y_count, 2);
    CHECK_EQ_U64(test, jui_component_state(&month_engine.tables, jui_component_row(&month_engine.tables, 2)), 0);
}

CTEST_SUITE("entry_cells",
            { "a_day_that_cannot_be_chosen_looks_so", a_day_that_cannot_be_chosen_looks_so },
            { "marks_stay_beside_today", marks_stay_beside_today },
            { "trouble_of_the_main_entry_is_told", trouble_of_the_main_entry_is_told },
            { "a_full_month_draws_all_in_sight", a_full_month_draws_all_in_sight },
            { "entries_of_another_month_do_not_count", entries_of_another_month_do_not_count })
