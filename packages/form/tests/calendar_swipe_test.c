#include "ctest/ctest.h"
#include "month_kit.h"
#include "packages/form/src/parts.h"

#include <string.h>

#include "records/records.h"

enum {
    buf_room = 512,
    unit_px = jui_pointer_unit,
    step_ms = 20000,
    swipe_y_day = 200,
    swipe_y_title = 18,
    swipe_y_weekday = 54,
    cal_type = 4,
    range_type = 3,
    slot_range_start = 1,
    slot_range_end = 2,
    slot_range_open = 5
};

static uint8_t rec_buf[buf_room];
static uint32_t rec_seq = 1000;
static uint64_t rec_time;

static uint32_t text_len(const char *text) {
    uint32_t len = 0;
    while (text[len] != 0) {
        len++;
    }
    return len;
}

static bool same_word(JuiBytes words, const char *expected) {
    uint32_t len = text_len(expected);
    return words.length == len && memcmp(words.bytes, expected, len) == 0;
}

static bool data_equals(const char *path, const char *wanted) {
    JuiBytes key = {(const uint8_t *)path, text_len(path)};
    uint32_t found = jui_data_find(&month_engine.data, jui_data_root(&month_engine.data, 0), key);
    return jui_data_kind(&month_engine.data, found) == jui_kind_string && same_word(jui_data_text(&month_engine.data, found), wanted);
}

static bool has_cell(const char *name) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell && same_word(month_row_name(entry), name)) {
            return true;
        }
    }
    return false;
}

static const JuiA11yRow *find_cell(const char *name) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell && same_word(month_row_name(entry), name)) {
            return entry;
        }
    }
    return 0;
}

static void send_ptr(uint32_t phase, uint32_t left, uint32_t top, uint32_t buttons) {
    RecordsWriter writer;
    rec_seq++;
    rec_time += step_ms;
    records_writer_open(&writer, rec_buf, buf_room, rec_seq);
    RecordsPointer *event = records_writer_start(&writer, records_kind_pointer, 0);
    event->phase = phase;
    event->buttons = buttons;
    event->pos_x = (int32_t)left * unit_px;
    event->pos_y = (int32_t)top * unit_px;
    event->time = rec_time;
    JuiBytes bytes = {rec_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&month_engine, bytes);
    jui_engine_frame(&month_engine);
}

static void swipe(uint32_t from_x, uint32_t to_x, uint32_t top, uint32_t buttons) {
    send_ptr(records_pointer_down, from_x, top, buttons);
    int32_t dist = (int32_t)to_x - (int32_t)from_x;
    for (int32_t step = 1; step <= 6; step++) {
        int32_t cur = (int32_t)from_x + dist * step / 6;
        send_ptr(records_pointer_move, (uint32_t)cur, top, buttons);
    }
    send_ptr(records_pointer_up, to_x, top, buttons);
}

static void setup_plain(const char *day, const char *month) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_setup_root(day, month, 0);
    jui_engine_frame(&month_engine);
}

static void setup_range(void) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_add_component(0, range_type, "root");
    month_prop_text(0, "Stay");
    month_data_text("/start", "2026-12-24");
    month_data_text("/end", "2026-12-27");
    month_prop_bind(slot_range_start, "/start");
    month_prop_bind(slot_range_end, "/end");
    month_prop_number(slot_range_open, 1);
    jui_engine_frame(&month_engine);
}

static void send_key(uint32_t key) {
    RecordsWriter writer;
    rec_seq++;
    rec_time += step_ms;
    records_writer_open(&writer, rec_buf, buf_room, rec_seq);
    RecordsKey *event = records_writer_start(&writer, records_kind_key, 0);
    event->phase = records_key_down;
    event->code = key;
    JuiBytes bytes = {rec_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&month_engine, bytes);
    jui_engine_frame(&month_engine);
}

static void swipe_from_day_title_and_weekday_turns_month(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    swipe(300, 60, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2027-01") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    swipe(60, 300, swipe_y_title, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 2);
    swipe(60, 300, swipe_y_weekday, records_button_touch);
    CHECK(test, data_equals("/month", "2026-11") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 3);
}

static void swipe_threshold_47_vs_48(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_down, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 153, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 153, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 0);
    send_ptr(records_pointer_down, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 152, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 152, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2027-01") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
}

static void long_swipe_and_return_turns_once(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_down, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 60, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 300, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2027-01") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
    swipe(300, 60, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2027-02") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 2);
}

static void swipe_40_and_back_chooses_nothing(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    const JuiA11yRow *cell = find_cell("2026-12-10");
    CHECK(test, cell != 0);
    if (cell == 0) {
        return;
    }
    uint32_t start_x = sdk_left(cell->point) + sdk_width(cell->size) / 2;
    uint32_t start_y = sdk_top(cell->point) + sdk_height(cell->size) / 2;
    send_ptr(records_pointer_down, start_x, start_y, records_button_touch);
    send_ptr(records_pointer_move, start_x + 40, start_y, records_button_touch);
    send_ptr(records_pointer_move, start_x, start_y, records_button_touch);
    send_ptr(records_pointer_up, start_x, start_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 0);
}

static void tap_day_cell(ctest_t *test, const char *name) {
    const JuiA11yRow *cell = find_cell(name);
    CHECK(test, cell != 0);
    if (cell == 0) {
        return;
    }
    uint32_t center_x = sdk_left(cell->point) + sdk_width(cell->size) / 2;
    uint32_t center_y = sdk_top(cell->point) + sdk_height(cell->size) / 2;
    send_ptr(records_pointer_down, center_x, center_y, records_button_touch);
    send_ptr(records_pointer_up, center_x, center_y, records_button_touch);
}

static void range_picker_swipe_mid_selection(ctest_t *test) {
    setup_range();
    tap_day_cell(test, "2026-12-20");
    CHECK(test, data_equals("/start", "2026-12-24") && data_equals("/end", "2026-12-27"));
    swipe(300, 60, 260, records_button_touch);
    CHECK(test, has_cell("2027-01-10"));
    tap_day_cell(test, "2027-01-10");
    CHECK(test, data_equals("/start", "2026-12-20") && data_equals("/end", "2027-01-10"));
}

static void mouse_drag_does_not_turn(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_move, 300, swipe_y_day, 0);
    swipe(300, 60, swipe_y_day, 1);
    CHECK(test, data_equals("/month", "2026-12") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 0);
    setup_plain("2026-12-24", "2026-12");
    swipe(300, 60, swipe_y_day, 1);
    CHECK(test, data_equals("/month", "2026-12") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 0);
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_down, 300, swipe_y_day, 1);
    send_ptr(records_pointer_move, 200, swipe_y_day, 1);
    send_ptr(records_pointer_up, 200, swipe_y_day, 1);
    CHECK(test, data_equals("/month", "2026-12") && data_equals("/day", "2026-12-24"));
    CHECK_EQ_U64(test, month_engine.action_count, 0);
}

static void agent_write_month_mid_swipe(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_down, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 280, swipe_y_day, records_button_touch);
    month_data_text("/month", "2025-06");
    jui_engine_frame(&month_engine);
    send_ptr(records_pointer_move, 220, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 220, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2025-07") && data_equals("/day", "2026-12-24"));
}

static void agent_write_value_mid_swipe(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_down, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 280, swipe_y_day, records_button_touch);
    month_data_text("/day", "2025-06-15");
    jui_engine_frame(&month_engine);
    send_ptr(records_pointer_move, 220, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 220, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2027-01") && data_equals("/day", "2025-06-15"));
}

static void agent_write_value_only_mid_swipe(ctest_t *test) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_add_component(0, cal_type, "root");
    month_data_text("/day", "2026-12-24");
    month_prop_bind(0, "/day");
    month_prop_action("turn");
    jui_engine_frame(&month_engine);
    send_ptr(records_pointer_down, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 280, swipe_y_day, records_button_touch);
    month_data_text("/day", "2025-06-15");
    jui_engine_frame(&month_engine);
    send_ptr(records_pointer_move, 220, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 220, swipe_y_day, records_button_touch);
    CHECK(test, has_cell("2025-07-01") && data_equals("/day", "2025-06-15"));
}

static void calendar_without_month_path_and_fixed_value(ctest_t *test) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_add_component(0, cal_type, "root");
    month_prop_text(0, "2026-12-24");
    month_prop_action("turn");
    jui_engine_frame(&month_engine);
    CHECK(test, has_cell("2026-12-01"));
    swipe(300, 60, swipe_y_day, records_button_touch);
    CHECK(test, has_cell("2027-01-01") && !has_cell("2026-12-01"));
    CHECK_EQ_U64(test, month_engine.action_count, 1);
}

static void closed_range_picker_ignores_swipe(ctest_t *test) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_add_component(0, range_type, "root");
    month_prop_text(0, "Stay");
    month_data_text("/start", "2026-12-24");
    month_data_text("/end", "2026-12-27");
    month_prop_bind(slot_range_start, "/start");
    month_prop_bind(slot_range_end, "/end");
    month_prop_number(slot_range_open, 0);
    jui_engine_frame(&month_engine);
    swipe(300, 60, 20, records_button_touch);
    CHECK(test, data_equals("/start", "2026-12-24") && data_equals("/end", "2026-12-27"));
    CHECK_EQ_U64(test, month_engine.action_count, 0);
}

static void key_clears_pan_mark(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    uint32_t node = month_node_of(0);
    send_ptr(records_pointer_down, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 200, swipe_y_day, records_button_touch);
    CHECK(test, (sdk_state(node) >> form_pan_shift) == form_pan_turned);
    send_ptr(records_pointer_up, 200, swipe_y_day, records_button_touch);
    CHECK(test, (sdk_state(node) >> form_pan_shift) == 0);
    send_ptr(records_pointer_down, 300, swipe_y_title, records_button_touch);
    send_ptr(records_pointer_up, 300, swipe_y_title, records_button_touch);
    send_ptr(records_pointer_down, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 200, swipe_y_day, records_button_touch);
    CHECK(test, (sdk_state(node) >> form_pan_shift) == form_pan_turned);
    send_key(records_key_named_base + records_named_escape);
    CHECK(test, (sdk_state(node) >> form_pan_shift) == 0);
    send_ptr(records_pointer_up, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_down, 300, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 200, swipe_y_day, records_button_touch);
    CHECK(test, (sdk_state(node) >> form_pan_shift) == form_pan_turned);
    send_key(records_key_named_base + records_named_arrow_left);
    CHECK(test, (sdk_state(node) >> form_pan_shift) == 0);
    send_ptr(records_pointer_up, 200, swipe_y_day, records_button_touch);
}

static void no_words_taken_by_mouse_press(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_down, 300, swipe_y_day, 1);
    send_ptr(records_pointer_up, 300, swipe_y_day, 1);
    uint32_t node = month_node_of(0);
    CHECK_EQ_U64(test, sdk_word(node, 0), 0);
    CHECK_EQ_U64(test, sdk_word(node, 1), 0);
}

static void reverse_drag_before_turn_needs_48_other_way(ctest_t *test) {
    setup_plain("2026-12-24", "2026-12");
    send_ptr(records_pointer_down, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 170, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 230, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 230, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && data_equals("/day", "2026-12-24"));
    send_ptr(records_pointer_down, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 170, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 248, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 248, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2026-11") && data_equals("/day", "2026-12-24"));
}

CTEST_SUITE("calendar_swipe",
            { "swipe_from_day_title_and_weekday_turns_month", swipe_from_day_title_and_weekday_turns_month },
            { "swipe_threshold_47_vs_48", swipe_threshold_47_vs_48 },
            { "long_swipe_and_return_turns_once", long_swipe_and_return_turns_once },
            { "swipe_40_and_back_chooses_nothing", swipe_40_and_back_chooses_nothing },
            { "range_picker_swipe_mid_selection", range_picker_swipe_mid_selection },
            { "mouse_drag_does_not_turn", mouse_drag_does_not_turn },
            { "agent_write_month_mid_swipe", agent_write_month_mid_swipe },
            { "agent_write_value_mid_swipe", agent_write_value_mid_swipe },
            { "agent_write_value_only_mid_swipe", agent_write_value_only_mid_swipe },
            { "calendar_without_month_path_and_fixed_value", calendar_without_month_path_and_fixed_value },
            { "closed_range_picker_ignores_swipe", closed_range_picker_ignores_swipe },
            { "key_clears_pan_mark", key_clears_pan_mark },
            { "no_words_taken_by_mouse_press", no_words_taken_by_mouse_press },
            { "reverse_drag_before_turn_needs_48_other_way", reverse_drag_before_turn_needs_48_other_way })
