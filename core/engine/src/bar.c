#include "core/frame/motion.h"
#include "core/frame/panels.h"
#include "core/host/host.h"
#include "parts.h"

enum {
    touch_reach = 42,
    touch_pad = 12,
    reach_share = 3,
    halves = 2,
    still_slop = jui_scroll_slop / halves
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

static uint32_t mouse_reach(const JuiEngine *engine, const JuiScroll *scroll) {
    bool hovered = jui_frame_stands(&engine->frame, scroll->node, engine->drag.bar) && bar_way(scroll) == engine->drag.bar_across;
    return jui_host_token(hovered ? sdk_token_scrollbar_hover_size : sdk_token_scrollbar_size);
}

static bool on_thumb(const JuiThumb *thumb, uint32_t place, uint32_t pad) {
    return place + pad >= thumb->start && place < thumb->start + thumb->length + pad;
}

static bool by_finger(const JuiEngine *engine, const PointerInput *pointer) {
    return profile(engine) != records_scroll_desktop && (pointer->buttons & records_button_touch) != 0;
}

__attribute__((minsize)) static bool on_strip(const JuiEngine *engine, const JuiScroll *scroll, const JuiThumb *thumb, const PointerInput *pointer) {
    bool finger = by_finger(engine, pointer);
    bool desktop = profile(engine) == records_scroll_desktop;
    uint32_t breadth = scroll->axis == sdk_axis_horizontal ? sdk_height(scroll->rect.size) : sdk_width(scroll->rect.size);
    uint32_t wanted = finger ? touch_reach : mouse_reach(engine, scroll);
    uint32_t reach = wanted < breadth / reach_share ? wanted : breadth / reach_share;
    uint32_t side = across(pointer->point, scroll->axis);
    uint32_t place = along(pointer->point, scroll->axis);
    bool near = side < thumb->edge + jui_scroll_bar_inset && side + reach >= thumb->edge;
    bool track = place >= thumb->track_start && place - thumb->track_start < thumb->track;
    return near && (desktop ? track : on_thumb(thumb, place, finger ? touch_pad : 0));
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

__attribute__((minsize)) bool parts_reached(const JuiFrame *frame, uint32_t node, SdkPoint point) {
    uint32_t above = jui_frame_overlay_over(frame, point, sdk_size(1, 1));
    return parts_reachable(frame, node) && (above == jui_overlay_cap || jui_frame_owner(frame, node) == above);
}

static SdkPoint inner_of(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point) {
    SdkPoint inner = point;
    bool seen = jui_scroll_point(frame, scroll, point, &inner);
    (void)seen;
    return inner;
}

__attribute__((minsize)) static uint32_t bar_at(const JuiEngine *engine, const PointerInput *pointer, JuiThumb *thumb) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = jui_frame_bars(frame); i > 0; i--) {
        const JuiScroll *scroll = jui_frame_bar(frame, i - 1);
        PointerInput inner = *pointer;
        bool inside = jui_scroll_point(frame, scroll, pointer->point, &inner.point) && parts_reached(frame, scroll->node, pointer->point);
        bool shown = jui_scroll_bar_shown(engine, scroll, pointer->time) > 0;
        if (inside && shown && jui_scroll_thumb(engine, scroll, thumb) && on_strip(engine, scroll, thumb, &inner)) {
            return i - 1;
        }
    }
    return jui_row_none;
}

static void start_thumb(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    drag->thumb = true;
    drag->pressed = false;
    drag->undecided = false;
    drag->dragging = false;
    drag->gliding = false;
    drag->springing = false;
    drag->over = 0;
    scroll_fine_clear(engine);
    drag->place = jui_frame_place(&engine->frame, scroll->node);
    drag->bar = drag->place;
    drag->axis = scroll->axis;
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

static void arm_hold(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    if (drag->springing && scroll->axis == drag->axis && jui_frame_stands(&engine->frame, scroll->node, drag->place)) {
        drag->forward = drag->spring_place < 0;
    }
    drag->bar_hold = true;
    drag->bar_hold_at = time + jui_scroll_bar_hold_us;
    scroll_mark(engine, scroll->node);
}

__attribute__((minsize)) static bool press_on(JuiEngine *engine, const JuiScroll *scroll, const JuiThumb *thumb, const PointerInput *pointer) {
    uint32_t place = along(inner_of(&engine->frame, scroll, pointer->point), scroll->axis);
    engine->drag.bar_across = bar_way(scroll);
    engine->drag.last = place;
    engine->drag.grab = (int32_t)place - (int32_t)thumb->start;
    bool finger = by_finger(engine, pointer);
    if (finger && jui_engine_gliding(engine)) {
        arm_hold(engine, scroll, pointer->time);
    } else if (finger || on_thumb(thumb, place, 0)) {
        start_thumb(engine, scroll);
    } else {
        page(engine, scroll, place < thumb->start);
    }
    return !finger;
}

__attribute__((minsize)) bool bar_press(JuiEngine *engine, const PointerInput *pointer) {
    JuiDrag *drag = &engine->drag;
    drag->bar_hold = false;
    drag->thumb = false;
    if (by_finger(engine, pointer)) {
        drag->bar = parts_nowhere;
    }
    JuiThumb thumb;
    uint32_t index = bar_at(engine, pointer, &thumb);
    return index != jui_row_none && press_on(engine, jui_frame_bar(&engine->frame, index), &thumb, pointer);
}

__attribute__((minsize)) static uint32_t offset_for(const JuiScroll *scroll, const JuiThumb *thumb, int32_t start) {
    uint32_t travel = thumb->track - thumb->length;
    int32_t moved = start - (int32_t)thumb->track_start;
    uint32_t bounded = moved < 0 ? 0 : ((uint32_t)moved > travel ? travel : (uint32_t)moved);
    uint64_t limit = jui_scroll_limit(scroll);
    return travel == 0 ? 0 : jui_unsigned_of(((uint64_t)bounded * limit + travel / halves) / travel);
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

__attribute__((minsize)) static void drag_thumb(JuiEngine *engine, SdkPoint point) {
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = held_bar(engine, drag->place);
    JuiThumb thumb;
    if (scroll == 0 || !jui_scroll_thumb(engine, scroll, &thumb)) {
        return;
    }
    uint32_t place = along(inner_of(&engine->frame, scroll, point), scroll->axis);
    if (place == drag->last) {
        return;
    }
    drag->last = place;
    slide_to(engine, scroll, offset_for(scroll, &thumb, (int32_t)place - drag->grab));
}

__attribute__((minsize)) static void take_thumb(JuiEngine *engine, JuiPlace place) {
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = held_bar(engine, place);
    drag->bar_hold = false;
    drag->thumb = false;
    if (scroll == 0) {
        return;
    }
    parts_cancel_press(engine);
    start_thumb(engine, scroll);
}

bool bar_release(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    bool held = drag->thumb;
    if (held) {
        drag->moved_at = engine->clock;
        drag->bar = parts_nowhere;
    }
    drag->bar_hold = false;
    drag->thumb = false;
    return held;
}

__attribute__((noinline)) void bar_hand_back(JuiEngine *engine, uint64_t time) {
    engine->press.armed = bar_release(engine) && time < engine->press.down + jui_long_press_us;
}

static bool leaves_bar(const JuiDrag *drag, SdkPoint point) {
    return !select_near(point, drag->pan.start) && pan_sideways(drag, point) != drag->bar_across;
}

static bool wants_bar(const JuiDrag *drag, int32_t moved) {
    bool same = drag->bar_across == (drag->axis == sdk_axis_horizontal) && drag->moved.row == drag->place.row && drag->moved.item == drag->place.item;
    return !same || (moved < 0) != drag->carried_forward;
}

__attribute__((minsize)) static void take_moved(JuiEngine *engine, SdkPoint point, int32_t moved) {
    JuiDrag *drag = &engine->drag;
    if (drag->bar_hold && !wants_bar(drag, moved)) {
        return;
    }
    take_thumb(engine, drag->bar_hold ? drag->moved : drag->bar);
    if (!drag->thumb) {
        return;
    }
    drag->last = UINT32_MAX;
    drag->grab += moved < 0 ? 1 - still_slop : still_slop - 1;
    drag_thumb(engine, point);
}

__attribute__((minsize)) static void decide(JuiEngine *engine, const PointerInput *pointer) {
    SdkPoint point = pointer->point;
    JuiDrag *drag = &engine->drag;
    uint32_t axis = drag->bar_across ? sdk_axis_horizontal : sdk_axis_vertical;
    int32_t moved = (int32_t)along(point, axis) - (int32_t)along(drag->pan.start, axis);
    if (leaves_bar(drag, point)) {
        bar_hand_back(engine, pointer->time);
    } else if (moved >= still_slop || moved <= -still_slop) {
        take_moved(engine, point, moved);
    }
}

__attribute__((minsize)) bool bar_move(JuiEngine *engine, const PointerInput *pointer) {
    JuiDrag *drag = &engine->drag;
    if (drag->bar_hold && pointer->time >= drag->bar_hold_at) {
        take_thumb(engine, drag->moved);
    }
    if ((drag->thumb && drag->undecided) || drag->bar_hold) {
        decide(engine, pointer);
    } else if (drag->thumb) {
        drag_thumb(engine, pointer->point);
    }
    return drag->thumb;
}

static bool same_bar(const JuiDrag *drag, JuiPlace target) {
    return target.row == drag->bar_was.row && target.item == drag->bar_was.item && drag->bar_across == drag->bar_was_across;
}

__attribute__((minsize)) static uint32_t widen_start(JuiDrag *drag, JuiPlace target, uint32_t now, bool want) {
    bool same = same_bar(drag, target);
    if (want == drag->bar_wide && (!want || same)) {
        return drag->bar_wide_at;
    }
    uint32_t share = drag->bar_wide_share;
    uint32_t from = want ? (same ? share : 0) : jui_motion_full - share;
    if (want) {
        drag->bar_was = target;
        drag->bar_was_across = drag->bar_across;
    }
    drag->bar_wide = want;
    drag->bar_wide_moving = true;
    return jui_motion_start(now, from, JUI_THEME_WAY_OPENS);
}

static void widen_step(JuiDrag *drag, uint32_t now) {
    if (drag->bar_wide_moving) {
        uint32_t step = jui_motion_share(drag->bar_wide_at, now, JUI_THEME_WAY_OPENS);
        drag->bar_wide_share = drag->bar_wide ? step : jui_motion_full - step;
        drag->bar_wide_moving = step != jui_motion_full;
    }
}

static void widen(JuiEngine *engine, JuiPlace target) {
    JuiDrag *drag = &engine->drag;
    uint32_t now = jui_low_half(engine->clock);
    widen_step(drag, now);
    drag->bar_wide_at = widen_start(drag, target, now, target.row != jui_row_none);
    widen_step(drag, now);
}

void bar_tick(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    if (drag->bar_hold && engine->clock >= drag->bar_hold_at) {
        take_thumb(engine, drag->moved);
    }
    widen(engine, drag->bar);
}

__attribute__((minsize)) bool bar_hover(JuiEngine *engine, SdkPoint point) {
    JuiThumb thumb;
    PointerInput hovering = {.point = point, .time = engine->clock};
    uint32_t index = profile(engine) != records_scroll_desktop ? jui_row_none : bar_at(engine, &hovering, &thumb);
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
