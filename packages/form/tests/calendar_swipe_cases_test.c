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
    range_type = 3,
    slot_range_start = 1,
    slot_range_end = 2,
    slot_range_open = 5,
    hold_600ms = 600000,
    hold_700ms = 700000,
    below_gap = 40,
    side_out = 80,
    cal_type = 4,
    slot_cal_value = 0,
    slot_cal_month = 2,
    slot_cal_today = 11,
    cal_held_day = 0x100000
};

static uint8_t rec_buf[buf_room];
static uint32_t rec_seq = 2000;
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

static const JuiA11yRow *find_cell(const char *name) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &month_engine.frame.a11y_rows.rows[i];
        if (entry->role == sdk_role_cell && same_word(month_row_name(entry), name)) {
            return entry;
        }
    }
    return 0;
}

static bool has_cell(const char *name) {
    return find_cell(name) != 0;
}

static uint32_t find_entry_y(const char *needle) {
    for (uint32_t i = 0; i < month_engine.frame.a11y_count; i++) {
        const JuiA11y *entry = &month_engine.frame.a11y[i];
        JuiBytes name = jui_frame_name(&month_engine, entry->node, entry->text_offset, entry->text_length);
        if (entry->role == sdk_role_button && month_has_bytes(name, needle)) {
            return sdk_top(month_engine.frame.point[entry->node]) + sdk_height(month_engine.frame.size[entry->node]) / 2;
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

static void drag_by(uint32_t from_x, int32_t delta_x, uint32_t top, uint32_t buttons) {
    uint32_t to_x = (uint32_t)((int32_t)from_x + delta_x);
    send_ptr(records_pointer_down, from_x, top, buttons);
    send_ptr(records_pointer_move, to_x, top, buttons);
    send_ptr(records_pointer_up, to_x, top, buttons);
}

static void hold_at(uint32_t left, uint32_t top, uint64_t wait_us) {
    send_ptr(records_pointer_down, left, top, records_button_touch);
    rec_time += wait_us - step_ms;
    send_ptr(records_pointer_move, left, top, records_button_touch);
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

static void set_root_child(uint32_t child, bool present) {
    RecordsWriter writer;
    rec_seq++;
    records_writer_open(&writer, rec_buf, buf_room, rec_seq);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = 0;
    children->key = RECORDS_NONE;
    children->template = RECORDS_NONE;
    children->count = present ? 1 : 0;
    children->key_name = records_writer_tail(&writer, "children", 8);
    children->list = records_writer_tail(&writer, &child, present ? sizeof child : 0);
    JuiBytes bytes = {rec_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&month_engine, bytes);
    jui_engine_frame(&month_engine);
}

static void setup_entries(void) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_setup_root("2026-12-24", "2026-12", "2026-12-24");
    month_add_entry(1, (MonthEntry){"2026-12-24", "Evening watch", "18:00", 0, 0, true, true});
    month_add_entry(2, (MonthEntry){"2026-12-25", "Morning check", "09:00", 0, 0, false, true});
    month_attach_children();
    jui_engine_frame(&month_engine);
}

static void month_data_bool(const char *path, bool value) {
    RecordsWriter writer;
    rec_seq++;
    records_writer_open(&writer, rec_buf, buf_room, rec_seq);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, 0);
    record->surface = 0;
    record->value = records_value_boolean;
    record->number = value ? 1 : 0;
    record->path = records_writer_tail(&writer, path, text_len(path));
    JuiBytes bytes = {rec_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&month_engine, bytes);
}

static void setup_range(bool open) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_add_component(0, range_type, "root");
    month_prop_text(0, "Stay");
    month_data_text("/start", "2026-12-24");
    month_data_text("/end", "2026-12-27");
    month_data_bool("/open", open);
    month_prop_bind(slot_range_start, "/start");
    month_prop_bind(slot_range_end, "/end");
    month_prop_bind(slot_range_open, "/open");
    jui_engine_frame(&month_engine);
}

static uint32_t row_y(uint32_t row, uint32_t column) {
    const JuiA11yRow *cell = month_cell_at(row, column);
    return cell != 0 ? sdk_top(cell->point) + sdk_height(cell->size) / 2 : 0;
}

static uint32_t calendar_actions(void) {
    JuiBytes outbox = jui_engine_outbox(&month_engine);
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < outbox.length;) {
        RecordsHeader header;
        memcpy(&header, outbox.bytes + offset, sizeof header);
        if (header.kind == records_kind_action) {
            RecordsAction action;
            memcpy(&action, outbox.bytes + offset, sizeof action);
            count += action.component == 0 ? 1 : 0;
        }
        offset += header.length;
    }
    return count;
}

static void entries_short_swipe_then_agenda_stays(ctest_t *test) {
    setup_entries();
    uint32_t grid_y = row_y(2, 4);
    uint32_t entry_y = find_entry_y("Evening watch");
    CHECK(test, grid_y > 0 && entry_y > grid_y);
    drag_by(200, -40, grid_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12"));
    drag_by(200, -16, entry_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && calendar_actions() == 0);
    drag_by(200, -20, grid_y, records_button_touch);
    drag_by(200, -30, entry_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && calendar_actions() == 0);
    drag_by(200, -40, grid_y, records_button_touch);
    drag_by(200, -60, entry_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && calendar_actions() == 0);
}

static void entries_short_swipe_then_mouse_drag_on_entry_stays(ctest_t *test) {
    setup_entries();
    uint32_t grid_y = row_y(2, 4);
    uint32_t entry_y = find_entry_y("Evening watch");
    CHECK(test, grid_y > 0 && entry_y > grid_y);
    drag_by(200, -40, grid_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12"));
    drag_by(200, -60, entry_y, 1);
    CHECK(test, data_equals("/month", "2026-12") && calendar_actions() == 0);
}

static void short_swipe_then_right_button_drag_stays(ctest_t *test) {
    setup_entries();
    uint32_t grid_y = row_y(2, 4);
    CHECK(test, grid_y > 0);
    drag_by(200, -40, grid_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12"));
    drag_by(200, -60, grid_y, 2);
    CHECK(test, data_equals("/month", "2026-12") && month_engine.action_count == 0);
    drag_by(200, -60, grid_y, records_button_touch);
    CHECK(test, data_equals("/month", "2027-01") && month_engine.action_count == 1);
}

static void short_swipe_then_slide_out_bottom_row_stays(ctest_t *test) {
    setup_entries();
    uint32_t bottom_y = row_y(5, 4);
    uint32_t entry_y = find_entry_y("Evening watch");
    CHECK(test, bottom_y > 0 && entry_y > bottom_y);
    send_ptr(records_pointer_down, 200, bottom_y, records_button_touch);
    send_ptr(records_pointer_move, 160, bottom_y, records_button_touch);
    send_ptr(records_pointer_move, 160, entry_y, records_button_touch);
    send_ptr(records_pointer_up, 160, entry_y, records_button_touch);
    drag_by(200, -20, entry_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && calendar_actions() == 0);
}

static void range_picker_closed_swipe_keeps_month(ctest_t *test) {
    setup_range(false);
    drag_by(300, -240, 40, records_button_touch);
    CHECK(test, data_equals("/start", "2026-12-24") && data_equals("/end", "2026-12-27"));
    CHECK_EQ_U64(test, month_engine.action_count, 0);
    month_data_bool("/open", true);
    jui_engine_frame(&month_engine);
    CHECK(test, has_cell("2026-12-01") && !has_cell("2027-01-01") && !has_cell("2026-11-01"));
}

static void range_picker_mouse_drag_does_not_turn(ctest_t *test) {
    setup_range(true);
    drag_by(300, -240, 260, 1);
    CHECK(test, has_cell("2026-12-01") && !has_cell("2027-01-01"));
    CHECK(test, data_equals("/start", "2026-12-24") && data_equals("/end", "2026-12-27"));
    drag_by(300, -40, 260, records_button_touch);
    drag_by(300, -60, 260, 2);
    CHECK(test, has_cell("2026-12-01") && !has_cell("2027-01-01"));
    drag_by(300, -60, 260, records_button_touch);
    CHECK(test, has_cell("2027-01-01") && !has_cell("2026-12-01"));
}

static void reverse_drag_exact_47_vs_48(ctest_t *test) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_setup_root("2026-12-24", "2026-12", 0);
    jui_engine_frame(&month_engine);
    send_ptr(records_pointer_down, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 170, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 247, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 247, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && month_engine.action_count == 0);
    send_ptr(records_pointer_down, 200, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 170, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_move, 248, swipe_y_day, records_button_touch);
    send_ptr(records_pointer_up, 248, swipe_y_day, records_button_touch);
    CHECK(test, data_equals("/month", "2026-11") && month_engine.action_count == 1);
}

static void setup_wrapped_cal(void) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_add_component(0, form_form, "root");
    month_add_component(1, cal_type, "cal");
    month_data_text("/day", "2026-12-24");
    month_data_text("/month", "2026-12");
    month_prop_bind(slot_cal_value, "/day");
    month_prop_bind(slot_cal_month, "/month");
    month_prop_action("turn");
    set_root_child(1, true);
}

static void setup_wrapped_range(void) {
    rec_time = 0;
    month_start_calendar(390, 100);
    month_add_component(0, form_form, "root");
    month_add_component(1, range_type, "stay");
    month_prop_text(0, "Stay");
    month_data_text("/start", "2026-12-24");
    month_data_text("/end", "2026-12-27");
    month_data_bool("/open", true);
    month_prop_bind(slot_range_start, "/start");
    month_prop_bind(slot_range_end, "/end");
    month_prop_bind(slot_range_open, "/open");
    set_root_child(1, true);
}

static void play1_hold_remove_lift_return_calendar(ctest_t *test) {
    setup_wrapped_cal();
    uint32_t grid_y = row_y(2, 4);
    CHECK(test, grid_y > 0);
    hold_at(200, grid_y, hold_600ms);
    CHECK(test, (sdk_state(month_node_of(1)) >> form_pan_shift) == form_pan_mouse);
    set_root_child(1, false);
    send_ptr(records_pointer_up, 200, grid_y, records_button_touch);
    set_root_child(1, true);
    uint32_t node = month_node_of(1);
    CHECK(test, node != jui_row_none && (sdk_state(node) >> form_pan_shift) == 0);
    drag_by(300, -180, grid_y, records_button_touch);
    CHECK(test, data_equals("/month", "2027-01") && has_cell("2027-01-01"));
}

static void play1_hold_remove_lift_return_range(ctest_t *test) {
    setup_wrapped_range();
    uint32_t grid_y = row_y(2, 4);
    CHECK(test, grid_y > 0);
    hold_at(200, grid_y, hold_600ms);
    CHECK(test, (sdk_state(month_node_of(1)) >> form_pan_shift) == form_pan_mouse);
    set_root_child(1, false);
    send_ptr(records_pointer_up, 200, grid_y, records_button_touch);
    set_root_child(1, true);
    uint32_t node = month_node_of(1);
    CHECK(test, node != jui_row_none && (sdk_state(node) >> form_pan_shift) == 0);
    drag_by(300, -180, grid_y, records_button_touch);
    CHECK(test, has_cell("2027-01-15") && !has_cell("2026-12-15"));
}

static void play2_short_swipe_then_bottom_exit_calendar(ctest_t *test) {
    setup_wrapped_cal();
    uint32_t grid_y = row_y(2, 4);
    uint32_t bottom_y = row_y(5, 4);
    uint32_t below_y = sdk_top(month_cell_at(5, 4)->point) + sdk_height(month_cell_at(5, 4)->size) + below_gap;
    CHECK(test, grid_y > 0 && bottom_y > grid_y);
    drag_by(200, -40, grid_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12"));
    send_ptr(records_pointer_down, 200, bottom_y, records_button_touch);
    send_ptr(records_pointer_move, 200, below_y, records_button_touch);
    send_ptr(records_pointer_move, 200 - side_out, below_y, records_button_touch);
    send_ptr(records_pointer_up, 200 - side_out, below_y, records_button_touch);
    CHECK(test, data_equals("/month", "2026-12") && has_cell("2026-12-01"));
}

static void play2_short_swipe_then_bottom_exit_range(ctest_t *test) {
    setup_wrapped_range();
    uint32_t grid_y = row_y(2, 4);
    uint32_t bottom_y = row_y(5, 4);
    uint32_t below_y = sdk_top(month_cell_at(5, 4)->point) + sdk_height(month_cell_at(5, 4)->size) + below_gap;
    CHECK(test, grid_y > 0 && bottom_y > grid_y);
    drag_by(200, -40, grid_y, records_button_touch);
    CHECK(test, has_cell("2026-12-01"));
    send_ptr(records_pointer_down, 200, bottom_y, records_button_touch);
    send_ptr(records_pointer_move, 200, below_y, records_button_touch);
    send_ptr(records_pointer_move, 200 - side_out, below_y, records_button_touch);
    send_ptr(records_pointer_up, 200 - side_out, below_y, records_button_touch);
    CHECK(test, has_cell("2026-12-15") && !has_cell("2027-01-15") && !has_cell("2026-11-15"));
}

static void play3_mouse_down_key_drag_out_calendar(ctest_t *test) {
    setup_wrapped_cal();
    uint32_t start_y = row_y(4, 1);
    uint32_t below_y = sdk_top(month_cell_at(5, 1)->point) + sdk_height(month_cell_at(5, 1)->size) + below_gap;
    CHECK(test, start_y > 0);
    send_ptr(records_pointer_down, 60, start_y, 1);
    send_key(records_key_named_base + records_named_arrow_down);
    send_ptr(records_pointer_move, 240, below_y, 1);
    send_ptr(records_pointer_up, 240, below_y, 1);
    CHECK(test, data_equals("/month", "2026-12") && has_cell("2026-12-15"));
}

static void play3_mouse_down_key_drag_out_range(ctest_t *test) {
    setup_wrapped_range();
    uint32_t start_y = row_y(4, 1);
    uint32_t below_y = sdk_top(month_cell_at(5, 1)->point) + sdk_height(month_cell_at(5, 1)->size) + below_gap;
    CHECK(test, start_y > 0);
    send_ptr(records_pointer_down, 60, start_y, 1);
    send_key(records_key_named_base + records_named_arrow_down);
    send_ptr(records_pointer_move, 240, below_y, 1);
    send_ptr(records_pointer_up, 240, below_y, 1);
    CHECK(test, has_cell("2026-12-15") && !has_cell("2026-11-15") && !has_cell("2027-01-15"));
}

static void hold_700ms_keeps_day_and_word(ctest_t *test) {
    setup_wrapped_cal();
    const JuiA11yRow *cell = find_cell("2026-12-10");
    CHECK(test, cell != 0);
    if (cell == 0) {
        return;
    }
    uint32_t center_x = sdk_left(cell->point) + sdk_width(cell->size) / 2;
    uint32_t center_y = sdk_top(cell->point) + sdk_height(cell->size) / 2;
    hold_at(center_x, center_y, hold_700ms);
    uint32_t node = month_node_of(1);
    CHECK(test, node != jui_row_none && (sdk_state(node) >> form_pan_shift) == form_pan_mouse);
    CHECK(test, (sdk_state(node) & form_serial_mask) == form_serial((FormDate){2026, 12, 10}));
    CHECK(test, (sdk_state(node) & cal_held_day) != 0);
    send_ptr(records_pointer_up, center_x, center_y, records_button_touch);
    CHECK(test, data_equals("/day", "2026-12-10"));
}

CTEST_SUITE("calendar_swipe_cases",
            { "entries_short_swipe_then_agenda_stays", entries_short_swipe_then_agenda_stays },
            { "entries_short_swipe_then_mouse_drag_on_entry_stays", entries_short_swipe_then_mouse_drag_on_entry_stays },
            { "short_swipe_then_right_button_drag_stays", short_swipe_then_right_button_drag_stays },
            { "short_swipe_then_slide_out_bottom_row_stays", short_swipe_then_slide_out_bottom_row_stays },
            { "range_picker_closed_swipe_keeps_month", range_picker_closed_swipe_keeps_month },
            { "range_picker_mouse_drag_does_not_turn", range_picker_mouse_drag_does_not_turn },
            { "reverse_drag_exact_47_vs_48", reverse_drag_exact_47_vs_48 },
            { "play1_hold_remove_lift_return_calendar", play1_hold_remove_lift_return_calendar },
            { "play1_hold_remove_lift_return_range", play1_hold_remove_lift_return_range },
            { "play2_short_swipe_then_bottom_exit_calendar", play2_short_swipe_then_bottom_exit_calendar },
            { "play2_short_swipe_then_bottom_exit_range", play2_short_swipe_then_bottom_exit_range },
            { "play3_mouse_down_key_drag_out_calendar", play3_mouse_down_key_drag_out_calendar },
            { "play3_mouse_down_key_drag_out_range", play3_mouse_down_key_drag_out_range },
            { "hold_700ms_keeps_day_and_word", hold_700ms_keeps_day_and_word })
