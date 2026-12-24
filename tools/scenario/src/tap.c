#include "runner.h"

enum {
    halves = 2,
    tap_bytes = 256,
    device_cap = 1 << 24
};

static _Alignas(8) uint8_t tap_buffer[tap_bytes];
static RecordsWriter tap_writer;
static uint32_t tap_sequence = UINT32_MAX / halves;

uint32_t runner_node(const JuiEngine *engine, uint32_t slot, uint32_t item) {
    uint32_t row = jui_component_row(&engine->tables, slot);
    for (uint32_t node = 0; node < engine->frame.nodes; node++) {
        if (engine->frame.row[node] == row && (item == RECORDS_NONE || invariant_place(&engine->frame, node) == item)) {
            return node;
        }
    }
    return RECORDS_NONE;
}

static int32_t device_of(uint32_t css, uint32_t scale) {
    uint32_t device = css * (scale > 0 ? scale : jui_scale_unit) / jui_scale_unit;
    int32_t value = 0;
    for (uint32_t bit = 1; bit < device_cap; bit <<= 1) {
        value |= (device & bit) != 0 ? (int32_t)bit : 0;
    }
    return value * jui_pointer_unit;
}

static JuiApplyStatus pointer(uint32_t phase, SdkPoint point, uint64_t time) {
    uint32_t scale = session_engine()->scale;
    records_writer_open(&tap_writer, tap_buffer, sizeof tap_buffer, tap_sequence);
    tap_sequence++;
    RecordsPointer *record = records_writer_start(&tap_writer, records_kind_pointer, 0);
    if (record == 0) {
        return jui_apply_full;
    }
    record->time = time;
    record->phase = phase;
    record->pos_x = device_of(sdk_left(point), scale);
    record->pos_y = device_of(sdk_top(point), scale);
    record->buttons = runner_finger() ? (uint32_t)records_button_touch : 0u;
    JuiBytes bytes = {tap_buffer, records_writer_finish(&tap_writer)};
    return session_apply(bytes);
}

bool runner_tap(uint32_t slot, uint32_t item, uint64_t time) {
    session_frame();
    const JuiEngine *engine = session_engine();
    uint32_t node = runner_node(engine, slot, item);
    if (node == RECORDS_NONE) {
        return fprintf(stderr, "tap: component slot %u item %u is not on screen\n", slot, item) < 0;
    }
    SdkPoint corner = engine->frame.point[node];
    SdkSize size = engine->frame.size[node];
    JuiShift shift = jui_frame_content_shift(&engine->frame, node);
    uint32_t across = sdk_left(corner) + sdk_width(size) / halves;
    uint32_t down = sdk_top(corner) + sdk_height(size) / halves;
    int64_t left = (int64_t)across - shift.across;
    int64_t top = (int64_t)down - shift.down;
    SdkPoint centre = sdk_point(left > 0 ? (uint32_t)left : 0, top > 0 ? (uint32_t)top : 0);
    bool pressed = pointer(records_pointer_down, centre, time) == jui_apply_ok;
    if (runner_input_frames()) {
        session_frame();
    }
    return pressed && pointer(records_pointer_up, centre, time) == jui_apply_ok;
}
