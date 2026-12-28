#include "parts.h"

#include "core/frame/panels.h"

uint32_t parts_node_at(const JuiFrame *frame, SdkPoint point) {
    for (uint32_t node = frame->nodes; node > 0; node--) {
        JuiRect rect = {frame->point[node - 1], frame->size[node - 1]};
        SdkPoint inner = point;
        if (jui_frame_content_point(frame, node - 1, point, &inner) && parts_inside(rect, inner) && parts_reachable(frame, node - 1)) {
            return node - 1;
        }
    }
    return jui_row_none;
}

void pan_press(JuiEngine *engine, SdkPoint point) {
    JuiDrag *drag = &engine->drag;
    drag->pan.armed = true;
    drag->pan.active = false;
    drag->pan.start = point;
    drag->pan.used = 0;
}

void pan_release(JuiEngine *engine) {
    engine->drag.pan.armed = false;
    engine->drag.pan.active = false;
}

static uint32_t offer(JuiEngine *engine, uint32_t node, uint32_t amount) {
    for (uint32_t depth = 0; node < engine->frame.nodes && depth < jui_frame_level_cap; depth++) {
        uint32_t used = parts_event(engine, node, sdk_event_scroll, amount);
        if (used != 0 && jui_frame_rows_at(&engine->frame, jui_frame_place(&engine->frame, node), sdk_axis_horizontal) != 0) {
            scroll_mark(engine, node);
        }
        if (used != 0) {
            return used;
        }
        node = engine->frame.parent[node];
    }
    return 0;
}

static int64_t apart(uint32_t from, uint32_t onto) {
    return (int64_t)from - (int64_t)onto;
}

static int64_t length_of(int64_t value) {
    return value < 0 ? -value : value;
}

bool pan_sideways(const JuiDrag *drag, SdkPoint point) {
    int64_t across = length_of(apart(sdk_left(drag->pan.start), sdk_left(point)));
    int64_t down = length_of(apart(sdk_top(drag->pan.start), sdk_top(point)));
    return drag->pan.active || (across > jui_scroll_slop && across > down);
}

__attribute__((minsize)) static void pan_by(JuiEngine *engine, int64_t pending) {
    JuiDrag *drag = &engine->drag;
    uint32_t size = parts_min(jui_unsigned_part(length_of(pending)), sdk_pack_mask);
    uint32_t amount = size | sdk_scroll_sideways | sdk_scroll_pan | (pending < 0 ? sdk_scroll_back : 0);
    uint32_t used = offer(engine, parts_node_at(&engine->frame, drag->pan.start), amount);
    if (used == 0) {
        return;
    }
    int64_t moved = pending < 0 ? -(int64_t)used : (int64_t)used;
    drag->pan.used = jui_signed_part(drag->pan.used + moved);
    if (!drag->pan.active) {
        drag->pan.active = true;
        parts_cancel_press(engine);
    }
}

__attribute__((minsize)) bool pan_move(JuiEngine *engine, SdkPoint point) {
    JuiDrag *drag = &engine->drag;
    drag->pan.armed = drag->pan.armed && !drag->dragging;
    if (!drag->pan.armed || !pan_sideways(drag, point)) {
        return false;
    }
    int64_t pending = apart(sdk_left(drag->pan.start), sdk_left(point)) - drag->pan.used;
    if (pending != 0) {
        pan_by(engine, pending);
    }
    return drag->pan.active;
}

static uint32_t offer_scroll(JuiEngine *engine, uint32_t node, uint32_t stop, uint32_t amount) {
    while (node != jui_row_none && node != stop && parts_event(engine, node, sdk_event_scroll, amount) == 0) {
        node = jui_frame_overlay_of(&engine->frame, node) == jui_overlay_cap ? engine->frame.parent[node] : jui_row_none;
    }
    return node;
}

__attribute__((minsize)) void scroll_input(JuiEngine *engine, SdkPoint point, uint32_t amount) {
    engine->drag.mouse = point;
    uint32_t stop = scroll_owner(engine, point, amount);
    uint32_t hit = parts_node_at(&engine->frame, point);
    uint32_t host = jui_frame_host(&engine->frame, hit);
    bool face = host != hit && engine->frame.parent[hit] != host;
    uint32_t node = offer_scroll(engine, face ? engine->frame.parent[hit] : hit, stop, amount);
    if (node == stop) {
        node = scroll_wheel(engine, point, amount) ? jui_row_none : offer_scroll(engine, stop, jui_row_none, amount);
    }
    if (node != jui_row_none) {
        input_scrolled(engine, node);
    }
}
