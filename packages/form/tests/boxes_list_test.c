#include "ctest/ctest.h"
#include "month_kit.h"

static void list_expect(ctest_t *test, bool condition) {
    CHECK(test, condition);
}

static void chosen_day_alone_in_box_list(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-22", "Low Field", "18:00", 0, 0, true, true});
    month_add_entry(2, (MonthEntry){"2027-01-22", "Lamp Parade", "20:00", 0, 0, false, true});
    month_add_entry(3, (MonthEntry){"2027-01-23", "Orchid Hall", "19:00", 0, 0, true, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Friday 22 January"));
    list_expect(test, month_draw_contains("Low Field") && month_draw_contains("Lamp Parade"));
    list_expect(test, !month_draw_contains("Orchid Hall") && !month_draw_contains("Saturday 23 January"));
    CHECK_EQ_U64(test, month_engine.frame.target_count, 3);
    month_data_text("/day", "2027-01-23");
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Saturday 23 January") && month_draw_contains("Orchid Hall"));
    list_expect(test, !month_draw_contains("Low Field") && !month_draw_contains("Lamp Parade"));
    CHECK_EQ_U64(test, month_engine.frame.target_count, 2);
    month_set_device(records_device_browser);
    month_send_named(records_named_tab);
    CHECK_EQ_U64(test, month_focused_node(), month_node_of(0));
    month_send_named(records_named_tab);
    uint32_t entry = month_focused_node();
    list_expect(test, entry != month_node_of(0) && entry != jui_row_none);
    month_send_named(records_named_tab);
    CHECK_EQ_U64(test, month_focused_node(), jui_row_none);
}

static void chosen_day_without_entry_has_heading_and_empty(ctest_t *test) {
    month_start_boxes("2027-01-20", "2027-01-16");
    month_prop_text(month_empty_text, "Nothing here");
    month_add_main(1, "2027-01-22", "Plain");
    month_attach_children();
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Wednesday 20 January"));
    list_expect(test, month_draw_contains("Nothing here") && !month_draw_contains("Plain"));
}

static void month_arrow_uses_that_month_when_chosen_elsewhere(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_main(1, "2027-01-22", "Low Field");
    month_add_main(2, "2027-02-08", "February First");
    month_add_main(3, "2027-02-12", "February Later");
    month_attach_children();
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Friday 22 January") && month_draw_contains("Low Field"));
    month_send_named(records_named_tab);
    month_send_named(records_named_page_down);
    list_expect(test, month_draw_contains("Monday 8 February") && month_draw_contains("February First"));
    list_expect(test, !month_draw_contains("February Later") && !month_draw_contains("Low Field"));
    month_send_named(records_named_page_up);
    list_expect(test, month_draw_contains("Friday 22 January") && month_draw_contains("Low Field"));
}

static void chosen_day_rows_main_first_then_time(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-22", "Late", "20:00", 0, 0, false, false});
    month_add_entry(2, (MonthEntry){"2027-01-22", "Main", "18:00", 0, 0, true, false});
    month_add_entry(3, (MonthEntry){"2027-01-22", "Early", "09:00", 0, 0, false, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    uint32_t main = month_top_of("Main"), early = month_top_of("Early"), late = month_top_of("Late");
    list_expect(test, main > 0 && main < early && early < late);
}

static void hidden_focused_entry_returns_focus_to_grid(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-22", "Low Field", "18:00", 0, 0, true, true});
    month_add_entry(2, (MonthEntry){"2027-01-23", "Orchid Hall", "19:00", 0, 0, true, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
    month_send_named(records_named_tab);
    CHECK_EQ_U64(test, month_focused_node(), month_node_of(0));
    month_send_named(records_named_tab);
    uint32_t entry = month_focused_node();
    list_expect(test, entry != jui_row_none && entry != month_node_of(0));
    month_data_text("/day", "2027-01-23");
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, month_focused_node(), month_node_of(0));
    list_expect(test, month_engine.focus.row != jui_row_none);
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
    list_expect(test, month_draw_contains("Lamplight Parade Gathering"));
    list_expect(test, month_draw_contains("Needs a yes"));
    list_expect(test, !month_draw_contains("Other Day"));
    list_expect(test, text_draws_fit(320));
    uint32_t entry = month_node_of(1);
    list_expect(test, entry != jui_row_none && sdk_height(month_engine.frame.size[entry]) > sdk_token(sdk_token_line_height_body));
}

static void box_list_height_follows_the_day_not_the_grid(ctest_t *test) {
    month_start_boxes("2027-01-22", "2027-01-16");
    month_add_main(1, "2027-01-22", "Low Field");
    month_add_side(2, "2027-01-22", "Lamp Parade", 0);
    month_add_main(3, "2027-01-23", "Orchid Hall");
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
    month_start_boxes("", "2027-01-16");
    month_add_entry(1, (MonthEntry){"2027-01-05", "Fifth", 0, 0, 0, true, false});
    month_add_entry(2, (MonthEntry){"2027-01-16", "Today Entry", 0, 0, 0, true, false});
    month_attach_children();
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Saturday 16 January") && month_draw_contains("Today Entry"));
    list_expect(test, !month_draw_contains("Fifth"));
}

static void no_chosen_day_elsewhere_lists_first_entry_day(ctest_t *test) {
    month_start_boxes("", "2027-02-16");
    month_add_main(1, "2027-01-12", "Twelfth");
    month_add_main(2, "2027-01-05", "Fifth");
    month_attach_children();
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Tuesday 5 January") && month_draw_contains("Fifth"));
    list_expect(test, !month_draw_contains("Twelfth"));
}

static void month_without_entries_shows_empty_without_day_heading(ctest_t *test) {
    month_start_boxes("", "2027-02-16");
    month_prop_text(month_empty_text, "Nothing here");
    month_attach_children();
    jui_engine_frame(&month_engine);
    list_expect(test, month_draw_contains("Nothing here"));
    uint32_t headings = 0;
    for (uint32_t i = 0; i < month_engine.frame.draw_count; i++) {
        const JuiDraw *draw = &month_engine.frame.draws[i];
        bool day_words = draw->kind == jui_draw_text && month_has_bytes(jui_frame_words(&month_engine.frame, draw), " January");
        headings += day_words ? 1 : 0;
    }
    CHECK_EQ_U64(test, headings, 0);
}

CTEST_SUITE("boxes_list",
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
