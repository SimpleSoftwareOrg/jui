#include "parts.h"

#include "core/frame/scroll.h"
#include "core/frame/window.h"

#include <string.h>

typedef struct {
    JuiVisibleRange range;
    bool hole;
} Seen;

static bool overlaps(uint32_t start, uint32_t extent, uint32_t other_start, uint32_t other_extent) {
    uint32_t own = extent > 0 ? extent : 1;
    return start < other_start + other_extent && other_start < start + own;
}

static SdkPoint view_start(const JuiFrame *frame, uint32_t parent) {
    SdkPoint start = frame->point[parent];
    const JuiScroll *scroll = jui_frame_scroll_of(frame, parent);
    uint32_t passed = scroll != 0 ? scroll->remainder : 0;
    bool across = scroll != 0 && scroll->axis == sdk_axis_horizontal;
    return sdk_point(sdk_left(start) + (across ? passed : 0), sdk_top(start) + (across ? 0 : passed));
}

static bool shown(const JuiFrame *frame, uint32_t parent, uint32_t child) {
    SdkPoint outer = view_start(frame, parent);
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
    Seen seen = {{node, 0, 0, 0, 0, {0, 0}}, false};
    seen.range.array = bound_array(engine, node, &seen.range.path);
    seen.range.length = jui_data_declared(&engine->data, seen.range.array);
    uint32_t end = frame->first[node] + frame->count[node];
    for (uint32_t child = frame->first[node]; seen.range.length > 0 && child < end; child++) {
        if (!jui_frame_hidden(frame, child) && shown(frame, node, child)) {
            seen.range.first = seen.range.count == 0 ? frame->index[child] : seen.range.first;
            seen.range.count++;
            seen.hole = seen.hole || frame->context[child] == jui_data_none;
        }
    }
    return seen;
}

static void report(JuiEngine *engine, uint32_t node) {
    Seen seen = seen_in(engine, node);
    if (seen.hole && !jui_frame_window_send(engine, &seen.range)) {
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
    jui_frame_windows_turn(engine);
}

__attribute__((minsize)) void window_reset(JuiEngine *engine) {
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        engine->windows[i] = (JuiWindowReport){jui_row_none, jui_row_none, jui_row_none, 0, 0, 0, 0};
    }
    engine->windows_asked = 0;
    engine->action_count = 0;
    parts_drag_reset(&engine->drag);
    engine->clock = 0;
    engine->input_unsettled = false;
    engine->data_unsettled = false;
    engine->tree_unsettled = false;
}
