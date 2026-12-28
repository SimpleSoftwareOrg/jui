#include "parts.h"

enum {
    lying_shift = 2
};

static uint32_t offset_of(const JuiEngine *engine, const JuiScroll *scroll) {
    return scroll->row > 0 ? scroll->offset : jui_frame_scrolled(engine, scroll->node);
}

static uint32_t open_ways(const JuiEngine *engine, const JuiScroll *scroll) {
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t offset = offset_of(engine, scroll);
    bool across = scroll->axis == sdk_axis_horizontal;
    uint32_t back = across ? jui_way_left : jui_way_up;
    uint32_t onward = across ? jui_way_right : jui_way_down;
    return (offset > 0 && limit > 0 ? back : 0) | (offset < limit ? onward : 0);
}

static bool holds(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point) {
    JuiRect whole = {frame->point[scroll->node], frame->size[scroll->node]};
    SdkPoint inner = point;
    return jui_frame_content_point(frame, scroll->node, point, &inner) && parts_inside(scroll->row > 0 ? whole : scroll->rect, inner);
}

static uint32_t ways_of(const JuiEngine *engine, bool anywhere) {
    const JuiFrame *frame = &engine->frame;
    uint32_t ways = 0;
    for (uint32_t i = 0; i < jui_frame_bars(frame); i++) {
        const JuiScroll *scroll = jui_frame_bar(frame, i);
        if (parts_reachable(frame, scroll->node) && (anywhere || holds(frame, scroll, engine->drag.mouse))) {
            ways |= open_ways(engine, scroll);
        }
    }
    return ways;
}

static bool drags_anywhere(const JuiFrame *frame) {
    for (uint32_t i = 0; i < frame->drag_areas.count; i++) {
        if (parts_reachable(frame, frame->drag_areas.items[i].node)) {
            return true;
        }
    }
    return false;
}

static bool drags(const JuiEngine *engine, bool anywhere) {
    if (anywhere) {
        return drags_anywhere(&engine->frame);
    }
    return engine->drag.held && capture_at(&engine->frame, engine->drag.mouse);
}

static bool taken(const JuiEngine *engine) {
    const JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = drag->dragging ? scroll_of_place(&engine->frame, drag->place) : 0;
    bool moved = scroll != 0 && offset_of(engine, scroll) != drag->start_offset;
    return drag->held && (engine->press.captured || (drag->thumb && !drag->undecided) || drag->pan.active || moved);
}

static uint32_t bar_ways(const JuiDrag *drag) {
    uint32_t ways = drag->thumb ? jui_way_up | jui_way_down : 0;
    return ways << (uint32_t)drag->bar_across * lying_shift;
}

uint32_t jui_engine_ways(const JuiEngine *engine) {
    const RecordsViewport *window = &engine->viewport_record;
    if (window->width == 0 || (window->device & records_device_window) != 0 || taken(engine)) {
        return jui_ways_all;
    }
    bool anywhere = !engine->drag.held && !engine->drag.mouse_known;
    return ways_of(engine, anywhere) | (drags(engine, anywhere) ? jui_way_left | jui_way_right : 0u) | bar_ways(&engine->drag);
}
