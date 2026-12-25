#include "parts.h"

static SdkPoint finger_at(const JuiDrag *drag) {
    if (!drag->dragging) {
        return drag->mouse;
    }
    return drag->axis == sdk_axis_horizontal ? sdk_point(drag->last, sdk_top(drag->mouse)) : sdk_point(sdk_left(drag->mouse), drag->last);
}

static const JuiScroll *scroll_at(const JuiFrame *frame, uint32_t node, uint32_t level) {
    const JuiScroll *scroll = scroll_around(frame, node);
    return level == 0 || scroll == 0 ? scroll : scroll_outside(frame, scroll);
}

static uint32_t place_in(const JuiEngine *engine, const JuiScroll *scroll, uint32_t node) {
    return scroll_along(engine->frame.point[node], scroll->axis) - (uint32_t)scroll_view_start(engine, scroll) - (uint32_t)scroll->over;
}

static uint32_t lines_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        if (frame->a11y_rows.rows[i].node == node) {
            return frame->size[node];
        }
    }
    return 0;
}

void hold_keep(JuiEngine *engine, bool due) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = due && engine->drag.held ? parts_node_at(frame, finger_at(&engine->drag)) : jui_row_none;
    for (uint32_t level = 0; level < jui_hold_cap; level++) {
        const JuiScroll *scroll = scroll_at(frame, node, level);
        engine->holds[level].part = parts_nowhere;
        if (scroll != 0) {
            engine->holds[level] = (JuiHold){jui_frame_place(frame, node), place_in(engine, scroll, node), level == 0 ? lines_of(frame, node) : 0};
        }
        node = scroll != 0 ? scroll->node : jui_row_none;
    }
}

static bool settle(JuiEngine *engine, uint32_t level) {
    const JuiFrame *frame = &engine->frame;
    JuiHold hold = engine->holds[level];
    uint32_t node = hold.part.row != jui_row_none ? jui_frame_find(frame, hold.part.row, hold.part.item) : jui_row_none;
    const JuiScroll *scroll = scroll_at(frame, node, level);
    if (scroll == 0 || jui_frame_hidden(frame, node) || (hold.lines != 0 && hold.lines != frame->size[node])) {
        return false;
    }
    int32_t way = (int32_t)(place_in(engine, scroll, node) - hold.place);
    int32_t window = (int32_t)scroll_along(scroll->rect.size, scroll->axis);
    if (way >= window || way <= -window) {
        return false;
    }
    uint32_t offset = jui_frame_scrolled(engine, scroll->node);
    uint32_t wanted = parts_min(jui_unsigned_part((int64_t)offset + way), jui_scroll_limit(scroll));
    anchor_shift(engine, scroll->node, (int64_t)wanted - offset);
    return wanted != offset;
}

bool hold_settle(JuiEngine *engine) {
    bool outer = settle(engine, 1);
    return settle(engine, 0) || outer;
}
