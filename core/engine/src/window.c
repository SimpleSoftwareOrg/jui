#include "parts.h"

#include <string.h>

static const uint8_t range_name[] = "jui.visibleRange";
static const uint8_t key_name[] = "name";
static const uint8_t key_context[] = "context";
static const uint8_t key_path[] = "path";
static const uint8_t key_first[] = "first";
static const uint8_t key_count[] = "count";
static const uint8_t key_length[] = "length";

enum {
    range_members = 4,
    action_members = 2
};

typedef struct {
    uint32_t first;
    uint32_t count;
    uint32_t length;
    bool hole;
    JuiBytes path;
} Seen;

static bool overlaps(uint32_t start, uint32_t extent, uint32_t other_start, uint32_t other_extent) {
    uint32_t own = extent > 0 ? extent : 1;
    return start < other_start + other_extent && other_start < start + own;
}

static bool shown(const JuiFrame *frame, uint32_t parent, uint32_t child) {
    SdkPoint outer = frame->point[parent];
    SdkPoint inner = frame->point[child];
    bool across = overlaps(sdk_left(inner), sdk_width(frame->size[child]), sdk_left(outer), sdk_width(frame->size[parent]));
    return across && overlaps(sdk_top(inner), sdk_height(frame->size[child]), sdk_top(outer), sdk_height(frame->size[parent]));
}

static uint32_t bound_array(const JuiEngine *engine, uint32_t node, JuiBytes *path) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    if (!jui_children_template(children, &template_slot, path)) {
        return jui_data_none;
    }
    return jui_data_find(&engine->data, engine->frame.context[node], *path);
}

static Seen seen_in(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    Seen seen = {0, 0, 0, false, {0, 0}};
    seen.length = jui_data_declared(&engine->data, bound_array(engine, node, &seen.path));
    uint32_t end = frame->first[node] + frame->count[node];
    for (uint32_t child = frame->first[node]; seen.length > 0 && child < end; child++) {
        if (shown(frame, node, child)) {
            seen.first = seen.count == 0 ? frame->index[child] : seen.first;
            seen.count++;
            seen.hole = seen.hole || frame->context[child] == jui_data_none;
        }
    }
    return seen;
}

static uint32_t report_of(JuiEngine *engine, uint32_t row) {
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        if (engine->windows[i].row == row) {
            return i;
        }
    }
    uint32_t slot = engine->window_next;
    engine->window_next = (slot + 1) % jui_window_cap;
    engine->windows[slot].row = row;
    engine->windows[slot].first = jui_row_none;
    engine->windows[slot].count = 0;
    return slot;
}

static void put_text(RecordsProgramWriter *writer, const uint8_t *text, uint32_t length) {
    records_program_text(writer, records_op_string, text, length);
}

static void put_number(RecordsProgramWriter *writer, const uint8_t *key, uint32_t length, uint32_t value) {
    put_text(writer, key, length);
    records_program_number(writer, value);
}

static uint32_t range_payload(JuiEngine *engine, const Seen *seen) {
    RecordsProgramWriter *writer = &engine->expr.writer;
    records_program_reset(writer);
    put_text(writer, key_name, sizeof key_name - 1);
    put_text(writer, range_name, sizeof range_name - 1);
    put_text(writer, key_context, sizeof key_context - 1);
    put_text(writer, key_path, sizeof key_path - 1);
    put_text(writer, seen->path.bytes, seen->path.length);
    put_number(writer, key_first, sizeof key_first - 1, seen->first);
    put_number(writer, key_count, sizeof key_count - 1, seen->count);
    put_number(writer, key_length, sizeof key_length - 1, seen->length);
    records_program_emit(writer, records_op_object, range_members, 0);
    records_program_emit(writer, records_op_object, action_members, 0);
    return records_program_finish(writer, engine->payload, jui_payload_bytes);
}

static void report(JuiEngine *engine, uint32_t node) {
    Seen seen = seen_in(engine, node);
    if (!seen.hole) {
        return;
    }
    JuiWindowReport *last = &engine->windows[report_of(engine, engine->frame.row[node])];
    if (last->first == seen.first && last->count == seen.count) {
        return;
    }
    last->first = seen.first;
    last->count = seen.count;
    if (!jui_frame_send(engine, engine->frame.row[node], range_payload(engine, &seen))) {
        engine->frame.refused++;
    }
}

void window_report(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (frame->count[node] > 0 && frame->index[frame->first[node]] != jui_row_none) {
            report(engine, node);
        }
    }
}

void window_reset(JuiEngine *engine) {
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        engine->windows[i].row = jui_row_none;
        engine->windows[i].first = jui_row_none;
        engine->windows[i].count = 0;
    }
    engine->window_next = 0;
    engine->action_count = 0;
    memset(&engine->drag, 0, sizeof engine->drag);
    engine->drag.row = jui_row_none;
    engine->drag.bar_row = jui_row_none;
    engine->drag.moved_row = jui_row_none;
    engine->clock = 0;
    engine->input_unsettled = false;
}
