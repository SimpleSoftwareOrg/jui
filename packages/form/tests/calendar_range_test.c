#include "ctest/ctest.h"
#include "month_kit.h"
#include "records/records.h"

enum {
    buffer_bytes = 256,
    cal_type = 4,
    slot_value = 0,
    slot_end = 1,
    slot_mode = 4,
    mode_range = 2
};

static uint8_t event_buffer[buffer_bytes];
static uint32_t event_sequence = 100;

static void send_record(RecordsWriter *writer) {
    JuiBytes bytes = {event_buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&month_engine, bytes);
}

static void send_key(uint32_t code, uint32_t modifiers) {
    RecordsWriter writer;
    event_sequence++;
    records_writer_open(&writer, event_buffer, buffer_bytes, event_sequence);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = code;
    key->modifiers = modifiers;
    send_record(&writer);
}

static void send_move(uint32_t left, uint32_t top) {
    RecordsWriter writer;
    event_sequence++;
    records_writer_open(&writer, event_buffer, buffer_bytes, event_sequence);
    RecordsPointer *event = records_writer_start(&writer, records_kind_pointer, 0);
    event->phase = records_pointer_move;
    event->pos_x = (int32_t)(left * jui_pointer_unit);
    event->pos_y = (int32_t)(top * jui_pointer_unit);
    send_record(&writer);
}

static void tap_cell(uint32_t row, uint32_t column) {
    const JuiA11yRow *cell = month_cell_at(row, column);
    month_tap_point(sdk_left(cell->point) + 4, sdk_top(cell->point) + 4);
}

static void hover_cell(uint32_t row, uint32_t column) {
    const JuiA11yRow *cell = month_cell_at(row, column);
    send_move(sdk_left(cell->point) + 4, sdk_top(cell->point) + 4);
    jui_engine_frame(&month_engine);
}

static void open_range_calendar(void) {
    month_start_calendar(360, 100);
    month_add_component(0, cal_type, "root");
    month_data_text("/first", "2026-12-24");
    month_data_text("/last", "2026-12-27");
    month_prop_number(slot_mode, mode_range);
    month_prop_bind(slot_value, "/first");
    month_prop_bind(slot_end, "/last");
    jui_engine_frame(&month_engine);
}

static bool cell_has_box(uint32_t row, uint32_t column, uint32_t style) {
    const JuiA11yRow *cell = month_cell_at(row, column);
    return cell != 0 && month_has_rect(cell, style);
}

static void check_committed_range(ctest_t *test, uint32_t start_col, uint32_t mid_col, uint32_t end_col) {
    CHECK(test, cell_has_box(4, start_col, sdk_box_button_primary));
    CHECK(test, cell_has_box(4, end_col, sdk_box_button_primary));
    CHECK(test, cell_has_box(4, mid_col, sdk_box_selection));
    CHECK(test, !cell_has_box(4, mid_col, sdk_box_placeholder));
}

static void preview_stops_after_undo_and_returns_after_redo(ctest_t *test) {
    open_range_calendar();
    check_committed_range(test, 4, 5, 7);
    tap_cell(2, 3);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    jui_engine_frame(&month_engine);
    CHECK(test, cell_has_box(2, 3, sdk_box_button_primary));
    CHECK(test, cell_has_box(2, 4, sdk_box_placeholder));
    CHECK(test, cell_has_box(2, 5, sdk_box_placeholder));
    send_key('z', records_modifier_control);
    jui_engine_frame(&month_engine);
    check_committed_range(test, 4, 5, 7);
    CHECK(test, !cell_has_box(2, 4, sdk_box_placeholder));
    CHECK(test, !cell_has_box(2, 5, sdk_box_placeholder));
    hover_cell(2, 6);
    CHECK(test, !cell_has_box(2, 4, sdk_box_placeholder));
    CHECK(test, !cell_has_box(3, 7, sdk_box_placeholder));
    send_key('z', records_modifier_control | records_modifier_shift);
    jui_engine_frame(&month_engine);
    CHECK(test, cell_has_box(2, 4, sdk_box_placeholder));
    CHECK(test, cell_has_box(2, 5, sdk_box_placeholder));
}

static void preview_stops_after_agent_write(ctest_t *test) {
    open_range_calendar();
    tap_cell(2, 3);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    jui_engine_frame(&month_engine);
    CHECK(test, cell_has_box(2, 4, sdk_box_placeholder));
    month_data_text("/first", "2026-12-20");
    month_data_text("/last", "2026-12-22");
    jui_engine_frame(&month_engine);
    CHECK(test, cell_has_box(3, 7, sdk_box_button_primary));
    CHECK(test, cell_has_box(4, 2, sdk_box_button_primary));
    CHECK(test, cell_has_box(4, 1, sdk_box_selection));
    CHECK(test, !cell_has_box(4, 1, sdk_box_placeholder));
    CHECK(test, !cell_has_box(2, 4, sdk_box_placeholder));
    CHECK(test, !cell_has_box(2, 5, sdk_box_placeholder));
}

static void escape_cancels_picking_only_while_picking(ctest_t *test) {
    open_range_calendar();
    tap_cell(2, 3);
    send_key(records_key_named_base + records_named_escape, 0);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    jui_engine_frame(&month_engine);
    CHECK(test, !cell_has_box(2, 4, sdk_box_placeholder));
    CHECK(test, cell_has_box(2, 3, sdk_box_button_primary));
    tap_cell(2, 3);
    send_key('z', records_modifier_control);
    send_key(records_key_named_base + records_named_escape, 0);
    send_key('z', records_modifier_control | records_modifier_shift);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    send_key(records_key_named_base + records_named_arrow_right, 0);
    jui_engine_frame(&month_engine);
    CHECK(test, cell_has_box(2, 4, sdk_box_placeholder));
}

CTEST_SUITE("calendar_range",
            { "preview_stops_after_undo_and_returns_after_redo", preview_stops_after_undo_and_returns_after_redo },
            { "preview_stops_after_agent_write", preview_stops_after_agent_write },
            { "escape_cancels_picking_only_while_picking", escape_cancels_picking_only_while_picking })
