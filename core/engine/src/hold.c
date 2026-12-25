#include "parts.h"

static SdkPoint finger_at(const JuiDrag *drag) {
    if (!drag->dragging) {
        return drag->mouse;
    }
    return drag->axis == sdk_axis_horizontal ? sdk_point(drag->last, sdk_top(drag->mouse)) : sdk_point(sdk_left(drag->mouse), drag->last);
}

static int64_t start_of(const JuiFrame *frame, uint32_t node, uint32_t axis) {
    JuiShift shift = jui_frame_outer_shift(frame, node);
    return (int64_t)scroll_along(frame->point[node], axis) - (axis == sdk_axis_horizontal ? shift.across : shift.down);
}

static int64_t place_in(const JuiEngine *engine, const JuiScroll *scroll, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    int64_t place = start_of(frame, node, scroll->axis) - start_of(frame, scroll->node, scroll->axis);
    return place + scroll->offset - jui_frame_scrolled(engine, scroll->node);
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
    const JuiScroll *scroll = scroll_around(frame, node);
    for (uint32_t level = 0; level < jui_hold_cap; level++) {
        engine->holds[level] = (JuiHold){parts_nowhere, parts_nowhere, 0, 0};
        if (scroll != 0) {
            uint32_t lines = level == 0 ? lines_of(frame, node) : 0;
            engine->holds[level] = (JuiHold){jui_frame_place(frame, scroll->node), jui_frame_place(frame, node), place_in(engine, scroll, node), lines};
            node = scroll->node;
            scroll = scroll_outside(frame, scroll);
        }
    }
}

static uint32_t node_of(const JuiFrame *frame, JuiPlace place) {
    uint32_t node = 0;
    while (node < frame->nodes && (!jui_frame_stands(frame, node, place) || jui_frame_hidden(frame, node))) {
        node++;
    }
    return node;
}

static bool settle(JuiEngine *engine, const JuiHold *hold) {
    const JuiFrame *frame = &engine->frame;
    if (hold->part.row == jui_row_none) {
        return false;
    }
    uint32_t node = node_of(frame, hold->part);
    const JuiScroll *scroll = jui_frame_scroll_of(frame, node_of(frame, hold->scroll));
    if (scroll == 0 || node == frame->nodes || (hold->lines != 0 && hold->lines != frame->size[node])) {
        return false;
    }
    int64_t way = place_in(engine, scroll, node) - hold->place;
    int64_t window = scroll_along(scroll->rect.size, scroll->axis);
    if (way >= window || way <= -window) {
        return false;
    }
    uint32_t offset = jui_frame_scrolled(engine, scroll->node);
    uint32_t wanted = parts_min(jui_unsigned_part(offset + way), jui_scroll_limit(scroll));
    anchor_shift(engine, scroll->node, (int64_t)wanted - offset);
    return wanted != offset;
}

bool hold_settle(JuiEngine *engine) {
    bool again = false;
    for (uint32_t level = jui_hold_cap; level > 0; level--) {
        again = settle(engine, &engine->holds[level - 1]) || again;
    }
    return again;
}
