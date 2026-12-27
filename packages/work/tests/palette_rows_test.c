#include "kit.h"

#include <string.h>

#include "ctest/ctest.h"

static void heading_is_no_target(ctest_t *test) {
    static const RowSpec rows[] = {{"a", "Alpha", 0, "Pages", 0, 0}, {"b", "Beta", 0, "Actions", 0, 0}};
    setup_wide(true, view_wide, "");
    data_rows(rows, 2);
    frame_at(0);
    frame_at(settle_ms);
    const JuiDraw *heading = find_draw_text("Pages");
    CHECK(test, heading != 0);
    if (heading == 0) {
        return;
    }
    uint32_t mid_x = sdk_left(heading->point) + 10;
    uint32_t mid_y = sdk_top(heading->point) + 4;
    jui_engine_outbox_clear(&engine);
    send_pointer(records_pointer_move, mid_x, mid_y);
    frame_at(0);
    CHECK_EQ_U64(test, engine.frame.marks.pointed_cursor, jui_pointed_nothing);
    CHECK_EQ_U64(test, jui_engine_cursor(&engine), jui_cursor_default);
    send_pointer(records_pointer_down, mid_x, mid_y);
    send_pointer(records_pointer_up, mid_x, mid_y);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(0), 0);
    send_key(key_up, 0);
    frame_at(0);
    const JuiA11yRow *opt = find_role(sdk_role_option, 0);
    CHECK(test, opt != 0 && (opt->flags & sdk_a11y_active) != 0);
}

static void hundred_rows_and_hundred_and_one(ctest_t *test) {
    setup_wide(true, view_wide, "");
    data_numbered_rows(100);
    frame_at(0);
    const JuiA11yRow *opt = find_role(sdk_role_option, 0);
    CHECK(test, opt != 0 && opt->down[1] == 100);
    CHECK(test, count_role(sdk_role_option) <= 48);
    data_numbered_rows(101);
    frame_at(0);
    opt = find_role(sdk_role_option, 0);
    CHECK(test, opt != 0 && opt->down[1] == 100);
    frame_at(settle_ms);
    for (uint32_t i = 0; i < 40; i++) {
        send_key(key_page_down, 0);
        frame_at(0);
    }
    frame_at(settle_ms);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "row-99"));
}

static void row_without_key_or_label_is_left_out_and_told(ctest_t *test) {
    static const RowSpec rows[] = {{0, "No key", 0, 0, 0, 0}, {"no-lbl", 0, 0, 0, 0, 0}, {"ok", "Valid", 0, 0, 0, 0}};
    setup_wide(true, view_wide, "");
    data_rows(rows, 3);
    frame_at(0);
    CHECK(test, !draws_text("No key"));
    CHECK(test, draws_text("Valid"));
    CHECK_EQ_U64(test, count_role(sdk_role_option), 1);
    uint32_t row = jui_component_row(&engine.tables, slot_palette);
    CHECK(test, jui_component_noted(&engine.tables, row, jui_note_unshown_told));
}

static void chosen_unbound_still_sends_action(ctest_t *test) {
    static const RowSpec rows[] = {{"only", "Only row", 0, 0, 0, 0}};
    setup_wide(false, view_wide, "");
    data_rows(rows, 1);
    frame_at(0);
    frame_at(settle_ms);
    jui_engine_outbox_clear(&engine);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK_EQ_U64(test, action_count(0), 1);
    CHECK(test, data_is_text("/chosen", ""));
}

static void empty_states_and_initial_selection(ctest_t *test) {
    setup_wide(true, view_wide, "");
    frame_at(0);
    CHECK(test, !draws_text("Nothing found"));
    CHECK_EQ_U64(test, count_role(sdk_role_listbox), 0);
    data_text("/query", "zzz");
    frame_at(0);
    CHECK(test, draws_text("Nothing found"));
    setup_wide(true, view_wide, "alpha");
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.anchor, 0);
    CHECK_EQ_U64(test, engine.focus.caret, 5);
}

static uint32_t role_of_slot(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        uint32_t node = engine.frame.a11y[i].node;
        if (node < engine.frame.nodes && engine.frame.row[node] == row) {
            return engine.frame.a11y[i].role;
        }
    }
    return sdk_role_none;
}

static const RowSpec pair[] = {{"a", "Alpha", "Note", "Pages", "Ctrl+A", 0}, {"b", "Beta", 0, "Pages", "Ctrl+B", 0}};

static void show_pair(uint32_t width) {
    setup_wide(true, width, "");
    data_rows(pair, 2);
    frame_at(0);
}

static void a_reader_hears_the_list(ctest_t *test) {
    show_pair(view_wide);
    CHECK_EQ_U64(test, role_of_slot(slot_palette), sdk_role_combobox);
    CHECK_EQ_U64(test, count_role(sdk_role_listbox), 1);
    const JuiA11yRow *list = find_role(sdk_role_listbox, 0);
    const JuiA11yRow *status = find_role(sdk_role_status, 0);
    CHECK(test, list != 0 && list->column == 0);
    CHECK(test, status != 0 && (status->flags & sdk_a11y_live_polite) != 0);
}

static void a_reader_hears_the_rows(ctest_t *test) {
    show_pair(view_wide);
    const JuiA11yRow *first = find_role(sdk_role_option, 0);
    const JuiA11yRow *second = find_role(sdk_role_option, 1);
    CHECK(test, first != 0 && bytes_are(row_name(first), "Pages, Alpha, Note, Ctrl+A"));
    CHECK(test, first->down[0] == 1 && first->down[1] == 2);
    CHECK(test, (first->flags & (sdk_a11y_active | sdk_a11y_selected)) == (sdk_a11y_active | sdk_a11y_selected));
    CHECK(test, second != 0 && bytes_are(row_name(second), "Beta, Ctrl+B"));
}

static void a_pointer_over_a_row_does_not_choose_it(ctest_t *test) {
    show_pair(view_wide);
    const JuiA11yRow *second = find_role(sdk_role_option, 1);
    uint32_t left = second != 0 ? sdk_left(second->point) + 10 : 0;
    uint32_t top = second != 0 ? sdk_top(second->point) + 10 : 0;
    send_pointer(records_pointer_move, left, top);
    frame_at(settle_ms);
    CHECK_EQ_U64(test, engine.frame.marks.pointed_cursor, jui_pointed_press);
    CHECK_EQ_U64(test, jui_engine_cursor(&engine), jui_cursor_pointer);
    send_key(key_enter, 0);
    frame_at(0);
    CHECK(test, data_is_text("/chosen", "a"));
}

static void a_narrow_window_shows_no_keys(ctest_t *test) {
    show_pair(390);
    CHECK(test, draws_text("Alpha"));
    CHECK(test, !draws_text("Ctrl+A"));
}

#define STOCK "Годишна проверка на всички запаси в склада"
#define REPORT "Месечна справка"

static void a_long_name_is_spoken_in_whole_letters(ctest_t *test) {
    enum { letters = 90, letter_bytes = 2, spoken_bytes = 160 };
    char label[letters * letter_bytes + 1] = "";
    for (uint32_t i = 0; i < letters; i++) {
        memcpy(label + i * letter_bytes, "\xD0\xB6", letter_bytes + 1);
    }
    const RowSpec rows[] = {
        {"a", STOCK, REPORT, "Страници", 0, 0},
        {"b", label, 0, 0, 0, 0},
    };
    setup_wide(true, view_wide, "");
    data_rows(rows, 2);
    frame_at(0);
    const JuiA11yRow *first = find_role(sdk_role_option, 0);
    const JuiA11yRow *second = find_role(sdk_role_option, 1);
    CHECK(test, first != 0 && bytes_are(row_name(first), "Страници, " STOCK ", " REPORT));
    CHECK(test, second != 0 && row_name(second).length == spoken_bytes);
    CHECK_EQ_U64(test, failures, 0);
}

static void text_keys_belong_to_field(ctest_t *test) {
    static const RowSpec rows[] = {{"a", "Alpha", 0, 0, 0, 0}, {"b", "Beta", 0, 0, 0, 0}};
    setup_wide(true, view_wide, "hello world");
    data_rows(rows, 2);
    frame_at(0);
    send_key(key_right, 0);
    send_key(key_left, records_modifier_control);
    send_key(key_home, 0);
    send_key(key_end, 0);
    frame_at(0);
    CHECK_EQ_U64(test, engine.focus.caret, 11);
    const JuiA11yRow *first = find_role(sdk_role_option, 0);
    CHECK(test, first != 0 && (first->flags & sdk_a11y_active) != 0);
    CHECK_EQ_U64(test, failures, 0);
}

CTEST_SUITE("palette_rows",
            {"heading_is_no_target", heading_is_no_target},
            {"hundred_rows_and_hundred_and_one", hundred_rows_and_hundred_and_one},
            {"row_without_key_or_label_is_left_out_and_told", row_without_key_or_label_is_left_out_and_told},
            {"chosen_unbound_still_sends_action", chosen_unbound_still_sends_action},
            {"empty_states_and_initial_selection", empty_states_and_initial_selection},
            {"a_reader_hears_the_list", a_reader_hears_the_list},
            {"a_reader_hears_the_rows", a_reader_hears_the_rows},
            {"a_pointer_over_a_row_does_not_choose_it", a_pointer_over_a_row_does_not_choose_it},
            {"a_narrow_window_shows_no_keys", a_narrow_window_shows_no_keys},
            {"a_long_name_is_spoken_in_whole_letters", a_long_name_is_spoken_in_whole_letters},
            {"text_keys_belong_to_field", text_keys_belong_to_field})
