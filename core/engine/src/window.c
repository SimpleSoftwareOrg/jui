#include "parts.h"

#include <string.h>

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

static void report(JuiEngine *engine, uint32_t node) {
    Seen seen = seen_in(engine, node);
    JuiWindowReport range = {engine->frame.row[node], seen.first, seen.count};
    if (seen.hole && !jui_frame_window_send(engine, &range, seen.path, seen.length)) {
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
