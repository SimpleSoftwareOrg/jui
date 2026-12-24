#include "core/frame/panels.h"
#include "core/host/host.h"
#include "parts.h"

enum {
    touch_reach = 12,
    reach_share = 3,
    halves = 2
};

static uint32_t along(SdkPoint point, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_left(point) : sdk_top(point);
}

static uint32_t across(SdkPoint point, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_top(point) : sdk_left(point);
}

static uint32_t profile(const JuiEngine *engine) {
    return engine->preferences_record.scroll;
}

static bool bar_way(const JuiScroll *scroll) {
    return scroll->axis == sdk_axis_horizontal;
}

static const JuiScroll *held_bar(const JuiEngine *engine, JuiPlace place) {
    const JuiScroll *own = engine->drag.bar_across ? jui_frame_rows_at(&engine->frame, place, sdk_axis_horizontal) : 0;
    return own != 0 ? own : scroll_of_place(&engine->frame, place);
}

static uint32_t reach_of(const JuiEngine *engine, const JuiScroll *scroll) {
    bool hovered = jui_frame_stands(&engine->frame, scroll->node, engine->drag.bar) && bar_way(scroll) == engine->drag.bar_across;
    uint32_t mouse = jui_host_token(hovered ? sdk_token_scrollbar_hover_size : sdk_token_scrollbar_size);
    return profile(engine) == records_scroll_desktop ? mouse : touch_reach;
}

static bool on_strip(const JuiScroll *scroll, const JuiThumb *thumb, SdkPoint point, uint32_t wanted) {
    uint32_t breadth = scroll->axis == sdk_axis_horizontal ? sdk_height(scroll->rect.size) : sdk_width(scroll->rect.size);
    uint32_t reach = wanted < breadth / reach_share ? wanted : breadth / reach_share;
    uint32_t side = across(point, scroll->axis);
    uint32_t place = along(point, scroll->axis);
    bool near = side < thumb->edge + jui_scroll_bar_inset && side + reach >= thumb->edge;
    return near && place >= thumb->track_start && place - thumb->track_start < thumb->track;
}

bool parts_reachable(const JuiFrame *frame, uint32_t node) {
    bool modal = frame->modal_first <= frame->target_count;
    for (uint32_t i = 0; modal && i < frame->overlay_count; i++) {
        const JuiOverlay *lifted = &frame->overlays[i];
        bool front = lifted->layer == sdk_overlay_modal && lifted->first_target == frame->modal_first;
        if (front && jui_frame_within(frame, node, lifted->node)) {
            return true;
        }
    }
    return !modal;
}

bool parts_reached(const JuiFrame *frame, uint32_t node, SdkPoint point) {
    uint32_t above = jui_frame_overlay_over(frame, point, sdk_size(1, 1));
    return parts_reachable(frame, node) && (above == jui_overlay_cap || jui_frame_owner(frame, node) == above);
}

static SdkPoint inner_of(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point) {
    SdkPoint inner = point;
    bool seen = jui_scroll_point(frame, scroll, point, &inner);
    (void)seen;
    return inner;
}

static uint32_t bar_at(const JuiEngine *engine, SdkPoint point, JuiThumb *thumb) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = jui_frame_bars(frame); i > 0; i--) {
        const JuiScroll *scroll = jui_frame_bar(frame, i - 1);
        SdkPoint inner = point;
        bool inside = jui_scroll_point(frame, scroll, point, &inner) && parts_reached(frame, scroll->node, point);
        if (inside && jui_scroll_thumb(scroll, thumb) && on_strip(scroll, thumb, inner, reach_of(engine, scroll))) {
            return i - 1;
        }
    }
    return jui_row_none;
}

static bool on_thumb(const JuiThumb *thumb, uint32_t place) {
    return place >= thumb->start && place - thumb->start < thumb->length;
}

static void start_thumb(JuiEngine *engine, const JuiScroll *scroll, uint32_t grab) {
    JuiDrag *drag = &engine->drag;
    drag->thumb = true;
    drag->bar_hold = false;
    drag->pressed = false;
    drag->dragging = false;
    drag->gliding = false;
    drag->springing = false;
    drag->over = 0;
    drag->place = jui_frame_place(&engine->frame, scroll->node);
    drag->axis = scroll->axis;
    drag->grab = grab;
    scroll_mark(engine, scroll->node);
}

static void page(JuiEngine *engine, const JuiScroll *scroll, bool back) {
    uint32_t view = sdk_axis_horizontal == scroll->axis ? sdk_width(scroll->rect.size) : sdk_height(scroll->rect.size);
    uint32_t step = view > jui_scroll_line ? view - jui_scroll_line : view;
    engine->drag.rest = 0;
    uint32_t left = scroll_by(engine, scroll, step, back);
    (void)left;
    scroll_mark(engine, scroll->node);
}

static void arm_hold(JuiEngine *engine, const JuiScroll *scroll, uint32_t grab, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    drag->bar_hold = true;
    drag->bar_hold_at = time + jui_scroll_bar_hold_us;
    drag->grab = grab;
    drag->moved = jui_frame_place(&engine->frame, scroll->node);
}

static bool press_on(JuiEngine *engine, const JuiScroll *scroll, const JuiThumb *thumb, const PointerInput *pointer) {
    uint32_t place = along(inner_of(&engine->frame, scroll, pointer->point), scroll->axis);
    bool grabbed = on_thumb(thumb, place) && jui_scroll_bar_shown(engine, scroll, pointer->time) > 0;
    engine->drag.last = place;
    if (profile(engine) == records_scroll_ios) {
        if (grabbed) {
            arm_hold(engine, scroll, place - thumb->start, pointer->time);
        }
        return false;
    }
    if (grabbed) {
        start_thumb(engine, scroll, place - thumb->start);
        return true;
    }
    if (profile(engine) != records_scroll_desktop) {
        return false;
    }
    page(engine, scroll, place < thumb->start);
    return true;
}

bool bar_press(JuiEngine *engine, const PointerInput *pointer) {
    JuiDrag *drag = &engine->drag;
    drag->bar_hold = false;
    drag->thumb = false;
    JuiThumb thumb;
    uint32_t index = bar_at(engine, pointer->point, &thumb);
    const JuiScroll *scroll = index != jui_row_none ? jui_frame_bar(&engine->frame, index) : 0;
    drag->bar_across = scroll != 0 && bar_way(scroll);
    return scroll != 0 && press_on(engine, scroll, &thumb, pointer);
}

static uint32_t offset_for(const JuiScroll *scroll, const JuiThumb *thumb, int64_t start) {
    uint32_t travel = thumb->track - thumb->length;
    int64_t moved = start - thumb->track_start;
    int64_t bounded = moved < 0 ? 0 : (moved > travel ? travel : moved);
    uint64_t limit = jui_scroll_limit(scroll);
    return travel == 0 ? 0 : jui_unsigned_of(((uint64_t)jui_unsigned_part(bounded) * limit + travel / halves) / travel);
}

static void slide_to(JuiEngine *engine, const JuiScroll *scroll, uint32_t offset) {
    if (scroll->row > 0) {
        rows_show(engine, scroll, offset);
    } else if (offset > 0) {
        anchor_slide(engine, scroll->node, offset);
    } else {
        anchor_top(engine, scroll->node);
    }
    scroll_mark(engine, scroll->node);
}

static void drag_thumb(JuiEngine *engine, SdkPoint point) {
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = held_bar(engine, drag->place);
    JuiThumb thumb;
    if (scroll == 0 || !jui_scroll_thumb(scroll, &thumb)) {
        return;
    }
    uint32_t place = along(inner_of(&engine->frame, scroll, point), scroll->axis);
    if (place == drag->last) {
        return;
    }
    drag->last = place;
    slide_to(engine, scroll, offset_for(scroll, &thumb, (int64_t)place - drag->grab));
}

static bool fire_hold(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = held_bar(engine, drag->moved);
    drag->bar_hold = false;
    if (scroll == 0) {
        return false;
    }
    parts_cancel_press(engine);
    engine->press.armed = false;
    start_thumb(engine, scroll, drag->grab);
    return true;
}

bool bar_move(JuiEngine *engine, const PointerInput *pointer) {
    JuiDrag *drag = &engine->drag;
    drag->bar_hold = drag->bar_hold && !drag->dragging;
    if (drag->bar_hold && pointer->time >= drag->bar_hold_at && !fire_hold(engine)) {
        return false;
    }
    if (!drag->thumb) {
        return false;
    }
    drag_thumb(engine, pointer->point);
    return true;
}

bool bar_release(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    bool held = drag->thumb;
    const JuiScroll *scroll = held ? held_bar(engine, drag->place) : 0;
    drag->bar_hold = false;
    drag->thumb = false;
    if (scroll != 0) {
        scroll_mark(engine, scroll->node);
    }
    return held;
}

bool bar_hover(JuiEngine *engine, SdkPoint point) {
    JuiThumb thumb;
    uint32_t index = profile(engine) != records_scroll_desktop ? jui_row_none : bar_at(engine, point, &thumb);
    if (index == jui_row_none) {
        engine->drag.bar = parts_nowhere;
        return false;
    }
    const JuiScroll *scroll = jui_frame_bar(&engine->frame, index);
    engine->drag.bar = jui_frame_place(&engine->frame, scroll->node);
    engine->drag.bar_across = bar_way(scroll);
    return true;
}

void bar_leave(JuiEngine *engine) {
    engine->drag.bar = parts_nowhere;
    engine->drag.bar_hold = false;
    engine->drag.thumb = false;
}
