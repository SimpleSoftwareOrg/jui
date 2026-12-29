#include "ctest/ctest.h"
#include "month_kit.h"

#include <string.h>

#include "records/records.h"

enum { action_room = 256, arrow_icon_previous = 2, arrow_icon_next = 3, week_step = 6 };

static uint32_t length_of(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static bool same_text(JuiBytes words, const char *expected) {
    uint32_t length = length_of(expected);
    return words.length == length && memcmp(words.bytes, expected, length) == 0;
}

static bool data_is(const char *path, const char *wanted) {
    JuiBytes key = {(const uint8_t *)path, length_of(path)};
    uint32_t found = jui_data_find(&month_engine.data, jui_data_root(&month_engine.data, 0), key);
    return jui_data_kind(&month_engine.data, found) == jui_kind_string && same_text(jui_data_text(&month_engine.data, found), wanted);
}

static uint32_t button_count(const char *name) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        count += entry->role == sdk_role_button && same_text(month_row_name(entry), name) ? 1 : 0;
    }
    return count;
}

static const JuiA11yRow *named_button(const char *name) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_button && same_text(month_row_name(entry), name)) {
            return entry;
        }
    }
    return 0;
}

static const JuiA11yRow *named_role(const char *name, uint32_t role) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == role && same_text(month_row_name(entry), name)) {
            return entry;
        }
    }
    return 0;
}

static bool inside_box(const JuiA11yRow *entry, SdkPoint point, SdkSize size) {
    return sdk_left(point) >= sdk_left(entry->point) && sdk_top(point) >= sdk_top(entry->point) &&
           sdk_left(point) + sdk_width(size) <= sdk_left(entry->point) + sdk_width(entry->size) &&
           sdk_top(point) + sdk_height(size) <= sdk_top(entry->point) + sdk_height(entry->size);
}

static bool has_icon(const JuiA11yRow *entry, uint32_t icon) {
    const JuiFrame *frame = &month_engine.frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind == jui_draw_icon && (draw->style >> sdk_pack_shift) == icon && inside_box(entry, draw->point, draw->size)) {
            return true;
        }
    }
    return false;
}

static bool before_first_week(const JuiA11yRow *entry) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *earlier = &month_engine.frame.a11y_rows.rows[i];
        if (earlier == entry) {
            return true;
        }
        if (earlier->role == sdk_role_row) {
            return false;
        }
    }
    return false;
}

static const JuiA11yRow *first_role(uint32_t role) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == role) {
            return entry;
        }
    }
    return 0;
}

static bool arrow_boxes(const JuiA11yRow *before, const JuiA11yRow *after) {
    bool sized = sdk_width(before->size) > 0 && sdk_height(before->size) > 0;
    bool together = before->size == after->size && sdk_top(before->point) == sdk_top(after->point);
    bool apart = sdk_left(after->point) - sdk_left(before->point) == week_step * sdk_width(before->size);
    return sized && together && apart;
}

static bool clear_arrow(const JuiA11yRow *entry) {
    uint32_t blocked = sdk_a11y_disabled | sdk_a11y_focusable;
    return (entry->flags & blocked) == 0;
}

static void check_arrow_pair(ctest_t *test, const JuiA11yRow *before, const JuiA11yRow *after) {
    CHECK(test, arrow_boxes(before, after));
    CHECK(test, has_icon(before, arrow_icon_previous));
    CHECK(test, has_icon(after, arrow_icon_next));
    CHECK(test, before_first_week(before));
    CHECK(test, before_first_week(after));
    CHECK(test, clear_arrow(before));
    CHECK(test, clear_arrow(after));
    const JuiA11yRow *cell = first_role(sdk_role_cell);
    CHECK(test, cell != 0 && sdk_width(cell->size) == sdk_width(before->size));
}

static void expect_arrows(ctest_t *test, const char *previous, const char *next) {
    const JuiA11yRow *before = named_button(previous);
    const JuiA11yRow *after = named_button(next);
    CHECK_EQ_U64(test, button_count(previous), 1);
    CHECK_EQ_U64(test, button_count(next), 1);
    CHECK(test, before != 0);
    CHECK(test, after != 0);
    if (before == 0 || after == 0) {
        return;
    }
    check_arrow_pair(test, before, after);
}

static void open_plain_calendar(const char *day, const char *month) {
    month_start_calendar(390, 100);
    month_setup_root(day, month, 0);
    jui_engine_frame(&month_engine);
}

static void plain_calendar_arrows_have_names_and_boxes(ctest_t *test) {
    open_plain_calendar("2026-12-19", "2026-12");
    expect_arrows(test, "Previous month", "Next month");
}

static void calendar_entries_arrows_have_names_and_boxes(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2026-12-19", "2026-12", 0);
    month_prop_text(month_empty_text, "Nothing planned");
    jui_engine_frame(&month_engine);
    expect_arrows(test, "Previous month", "Next month");
}

static void date_range_arrows_have_names_and_boxes(ctest_t *test) {
    month_start_calendar(390, 100);
    month_add_component(0, 3, "root");
    month_prop_text(0, "Stay");
    month_data_text("/start", "2026-12-19");
    month_data_text("/end", "2026-12-22");
    month_prop_bind(1, "/start");
    month_prop_bind(2, "/end");
    month_prop_number(5, 1);
    jui_engine_frame(&month_engine);
    expect_arrows(test, "Previous month", "Next month");
    const JuiA11yRow *after = named_button("Next month");
    CHECK(test, after != 0);
    if (after == 0) {
        return;
    }
    month_activate(after);
    CHECK(test, named_role("2027-01-19", sdk_role_cell) != 0);
    CHECK(test, named_role("2026-12-19", sdk_role_cell) == 0);
}

static void when_input_arrows_have_names_and_boxes(ctest_t *test) {
    month_start_calendar(390, 100);
    month_add_component(0, 9, "root");
    month_prop_text(0, "Slot");
    month_data_text("/when", "2027-01-09T20:00");
    month_prop_bind(1, "/when");
    month_prop_text(2, "false");
    month_prop_number(9, 1);
    jui_engine_frame(&month_engine);
    expect_arrows(test, "Previous month", "Next month");
    const JuiA11yRow *after = named_button("Next month");
    CHECK(test, after != 0);
    if (after == 0) {
        return;
    }
    month_activate(after);
    CHECK(test, named_role("2027-02-09", sdk_role_cell) != 0);
    CHECK(test, named_role("2027-01-09", sdk_role_cell) == 0);
    CHECK(test, data_is("/when", "2027-01-09T20:00"));
}

static void closed_when_input_has_no_arrows(ctest_t *test) {
    month_start_calendar(390, 100);
    month_add_component(0, 9, "root");
    month_prop_text(0, "Slot");
    month_prop_text(1, "2027-01-09T20:00");
    month_prop_text(2, "false");
    jui_engine_frame(&month_engine);
    CHECK_EQ_U64(test, button_count("Previous month"), 0);
    CHECK_EQ_U64(test, button_count("Next month"), 0);
}

static void copy_action(uint8_t *out, uint32_t *length) {
    JuiBytes action = jui_engine_outbox(&month_engine);
    *length = action.length < action_room ? action.length : 0;
    if (*length > 0) {
        memcpy(out, action.bytes, *length);
    }
}

static bool same_action(const uint8_t *one, uint32_t one_length, const uint8_t *two, uint32_t two_length) {
    if (one_length < sizeof(RecordsAction) || two_length < sizeof(RecordsAction)) {
        return false;
    }
    RecordsAction first;
    RecordsAction second;
    memcpy(&first, one, sizeof first);
    memcpy(&second, two, sizeof second);
    bool same = first.surface == second.surface && first.component == second.component && first.payload.length == second.payload.length;
    if (!same) {
        return false;
    }
    return first.payload.length == 0 || memcmp(one + first.payload.offset, two + second.payload.offset, first.payload.length) == 0;
}

static void check_action_matches(ctest_t *test, const uint8_t *saved, uint32_t saved_length) {
    JuiBytes action = jui_engine_outbox(&month_engine);
    CHECK(test, same_action(action.bytes, action.length, saved, saved_length));
}

static void reader_press_turns_next_month_and_writes_month(ctest_t *test) {
    open_plain_calendar("2026-12-19", "2026-12");
    const JuiA11yRow *after = named_button("Next month");
    CHECK(test, after != 0);
    if (after == 0) {
        return;
    }
    uint8_t saved[action_room];
    month_activate(after);
    CHECK(test, data_is("/month", "2027-01"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    CHECK(test, named_role("2027-01-19", sdk_role_cell) != 0 && named_role("2026-12-19", sdk_role_cell) == 0);
    uint32_t saved_length = 0;
    copy_action(saved, &saved_length);
    month_start_calendar(390, 100);
    month_setup_root("2026-12-19", "2026-12", 0);
    jui_engine_frame(&month_engine);
    const JuiA11yRow *tapped = named_button("Next month");
    CHECK(test, tapped != 0);
    if (tapped == 0) {
        return;
    }
    month_tap_point(sdk_left(tapped->point) + sdk_width(tapped->size) / 2, sdk_top(tapped->point) + sdk_height(tapped->size) / 2);
    CHECK(test, data_is("/month", "2027-01"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    check_action_matches(test, saved, saved_length);
}

static void read_only_calendar_arrows_still_turn(ctest_t *test) {
    month_start_calendar(390, 100);
    month_add_component(0, 4, "root");
    month_prop_text(0, "2026-12-19");
    month_data_text("/month", "2026-12");
    month_prop_bind(2, "/month");
    month_prop_action("pick_day");
    jui_engine_frame(&month_engine);
    CHECK(test, (month_engine.frame.a11y[0].flags & sdk_a11y_read_only) != 0);
    expect_arrows(test, "Previous month", "Next month");
    const JuiA11yRow *after = named_button("Next month");
    CHECK(test, after != 0);
    if (after == 0) {
        return;
    }
    month_activate(after);
    CHECK(test, data_is("/month", "2027-01"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    CHECK(test, named_role("2027-01-19", sdk_role_cell) != 0);
}

static void close_center(const JuiA11yRow *entry) {
    month_tap_point(sdk_left(entry->point) + sdk_width(entry->size) / 2, sdk_top(entry->point) + sdk_height(entry->size) / 2);
}

static void open_limited_calendar(void) {
    month_start_calendar(390, 100);
    month_setup_root("2027-01-09", "2027-01", 0);
    month_prop_text(month_least, "2027-01-05");
    month_prop_text(month_most, "2027-01-20");
    jui_engine_frame(&month_engine);
}

static bool disabled_cell(const char *name) {
    const JuiA11yRow *cell = named_role(name, sdk_role_cell);
    return cell != 0 && (cell->flags & sdk_a11y_disabled) != 0;
}

static void check_limited_press(ctest_t *test, const uint8_t *saved, uint32_t saved_length) {
    open_limited_calendar();
    const JuiA11yRow *tapped = named_button("Next month");
    CHECK(test, tapped != 0);
    if (tapped == 0) {
        return;
    }
    close_center(tapped);
    CHECK(test, data_is("/month", "2027-02") && data_is("/day", "2027-01-09"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    check_action_matches(test, saved, saved_length);
}

static void limits_do_not_stop_arrows(ctest_t *test) {
    open_limited_calendar();
    expect_arrows(test, "Previous month", "Next month");
    CHECK(test, disabled_cell("2027-01-01") && disabled_cell("2027-01-21"));
    const JuiA11yRow *after = named_button("Next month");
    CHECK(test, after != 0);
    if (after == 0) {
        return;
    }
    uint8_t saved[action_room];
    month_activate(after);
    CHECK(test, data_is("/month", "2027-02") && data_is("/day", "2027-01-09"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    uint32_t saved_length = 0;
    copy_action(saved, &saved_length);
    check_limited_press(test, saved, saved_length);
}

static void press_named_arrow(ctest_t *test, const char *name) {
    const JuiA11yRow *button = named_button(name);
    CHECK(test, button != 0);
    if (button != 0) {
        month_activate(button);
    }
}

static void week_view_arrows_move_weeks(ctest_t *test) {
    month_start_calendar(390, 100);
    month_setup_root("2026-12-29", "2026-12", 0);
    month_prop_number(3, 2);
    jui_engine_frame(&month_engine);
    expect_arrows(test, "Previous week", "Next week");
    press_named_arrow(test, "Next week");
    CHECK(test, data_is("/month", "2027-01"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    CHECK(test, named_role("2027-01-01", sdk_role_cell) != 0 && named_role("2026-12-29", sdk_role_cell) == 0);
    press_named_arrow(test, "Previous week");
    CHECK(test, data_is("/month", "2026-12"));
    CHECK_EQ_U64(test, month_engine.action_count, 2);
    CHECK(test, named_role("2026-12-31", sdk_role_cell) != 0 && named_role("2027-01-01", sdk_role_cell) == 0);
}

CTEST_SUITE("month_arrows",
            { "plain_calendar_arrows_have_names_and_boxes", plain_calendar_arrows_have_names_and_boxes },
            { "calendar_entries_arrows_have_names_and_boxes", calendar_entries_arrows_have_names_and_boxes },
            { "date_range_arrows_have_names_and_boxes", date_range_arrows_have_names_and_boxes },
            { "when_input_arrows_have_names_and_boxes", when_input_arrows_have_names_and_boxes },
            { "closed_when_input_has_no_arrows", closed_when_input_has_no_arrows },
            { "reader_press_turns_next_month_and_writes_month", reader_press_turns_next_month_and_writes_month },
            { "read_only_calendar_arrows_still_turn", read_only_calendar_arrows_still_turn },
            { "limits_do_not_stop_arrows", limits_do_not_stop_arrows },
            { "week_view_arrows_move_weeks", week_view_arrows_move_weeks })
