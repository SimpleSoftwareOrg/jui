#include <string.h>
#include "core/frame/motion.h"
#include "parts.h"

enum {
    longest_step_us = 100000, first_step_us = 33000, android_min_speed = 50, android_max_speed = 8000,
    glide_max_speed = 20000, per_mille = 1000, per_million = 1000000, ios_keep = 998,
    ios_min_speed = 50, ios_stop_speed = 20, ios_max_speed = 8000, carried_max_speed = 24000,
    bounce_min_speed = 60, rubber_percent = 55, hundred = 100, over_percent = 30,
    spring_rate = 12, settle_place = 500000, settle_age = 50, critical_factor = 2,
    any_way = 0, upright = 1
};

static bool ios_profile(const JuiEngine *engine) { return engine->preferences_record.scroll == records_scroll_ios; }
static bool desktop_profile(const JuiEngine *engine) { return engine->preferences_record.scroll == records_scroll_desktop; }
static bool reduced(const JuiEngine *engine) { return engine->preferences_record.motion == records_motion_reduced; }
static bool bouncy(const JuiEngine *engine) { return ios_profile(engine) && !reduced(engine); }
static int32_t as_signed(uint32_t value) { int32_t out = 0; memcpy(&out, &value, sizeof out); return out; }
static void fine_clear(JuiEngine *engine) { engine->drag.travel = 0; engine->scroll_dev = 0; }
static void fine_show(JuiEngine *engine, const JuiScroll *scroll, uint32_t mag) {
    uint32_t scrolled = jui_frame_scrolled(engine, scroll->node);
    engine->scroll_fine_offset = scrolled;
    if (engine->scale <= jui_scale_unit || scroll->row != 0) { engine->scroll_dev = 0; return; }
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t room = engine->drag.forward ? (limit > scrolled ? limit - scrolled : 0) : scrolled;
    mag = room < 32 && mag > room * per_million ? room * per_million : mag;
    int32_t dev = as_signed(((mag >> 6) * engine->scale + 8000000u) / 16000000u);
    engine->scroll_dev = engine->drag.forward ? dev : -dev;
}

__attribute__((noinline)) static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static int32_t rubber(int64_t pull, uint32_t extent) {
    int64_t size = magnitude(pull);
    int64_t shown = extent > 0 ? rubber_percent * size * extent / (rubber_percent * size + hundred * (int64_t)extent) : 0;
    int32_t most = jui_signed_part(parts_min(jui_unsigned_part(shown), extent * over_percent / hundred));
    return pull < 0 ? -most : most;
}

static int64_t unrubber(int32_t over, uint32_t extent) {
    int64_t size = magnitude(over);
    int64_t pull = size < extent ? hundred * (int64_t)extent * size / (rubber_percent * ((int64_t)extent - size)) : 0;
    return over < 0 ? -pull : pull;
}

uint32_t scroll_along(uint32_t packed, uint32_t axis) {
    return axis == sdk_axis_horizontal ? packed >> sdk_pack_shift : packed & sdk_pack_mask;
}

const JuiScroll *scroll_of_place(const JuiFrame *frame, JuiPlace place) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        if (jui_frame_stands(frame, frame->scrolls[i].node, place)) {
            return &frame->scrolls[i];
        }
    }
    return jui_frame_rows_at(frame, place, sdk_axis_vertical);
}

uint32_t scroll_step(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, uint32_t flags) {
    bool back = (flags & scroll_step_back) != 0;
    if (scroll->row > 0) {
        return rows_by(engine, scroll, delta, back);
    }
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t current = parts_min(jui_frame_scrolled(engine, scroll->node), limit);
    uint32_t step = back ? parts_min(delta, current) : parts_min(delta, limit - current);
    if ((flags & scroll_step_keep) != 0 && !parts_is_list(engine, engine->frame.row[scroll->node])) {
        jui_frame_scroll_to(engine, scroll->node, back ? current - step : current + step);
    } else if (back && delta - step > scroll_along(scroll->rect.size, scroll->axis)) {
        anchor_top(engine, scroll->node);
    } else {
        anchor_slide(engine, scroll->node, back ? current - step : current + step);
    }
    return delta - step;
}

uint32_t scroll_by(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, bool back) {
    engine->drag.gliding = false;
    engine->scroll_dev = 0;
    return scroll_step(engine, scroll, delta, back ? scroll_step_back : 0);
}

void scroll_mark(JuiEngine *engine, uint32_t node) {
    JuiDrag *drag = &engine->drag;
    bool shown = drag->bar_seen && jui_frame_stands(&engine->frame, node, drag->moved) && (drag->thumb || jui_scroll_bar_fading(engine));
    drag->shown_at = shown ? drag->shown_at : engine->clock;
    drag->bar_seen = true;
    drag->told = 0;
    drag->moved = jui_frame_place(&engine->frame, node);
    drag->moved_at = engine->clock;
}

static bool takes(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point, uint32_t amount) {
    bool sideways = (amount & sdk_scroll_sideways) != 0;
    bool fits = amount == 0 || sideways == (scroll->axis == sdk_axis_horizontal);
    SdkPoint inner = point;
    return fits && jui_scroll_point(frame, scroll, point, &inner) && jui_scroll_limit(scroll) > 0 && parts_reached(frame, scroll->node, point);
}

__attribute__((noinline)) static uint32_t innermost(const JuiFrame *frame, SdkPoint point, uint32_t below, uint32_t amount) {
    for (uint32_t i = below; i > 0; i--) {
        if (takes(frame, &frame->scrolls[i - 1], point, amount)) {
            return i - 1;
        }
    }
    return jui_row_none;
}

uint32_t scroll_owner(const JuiEngine *engine, SdkPoint point, uint32_t amount) {
    const JuiFrame *frame = &engine->frame;
    uint32_t index = innermost(frame, point, frame->scroll_count, amount);
    return index != jui_row_none ? frame->scrolls[index].node : jui_row_none;
}

__attribute__((minsize)) bool scroll_wheel(JuiEngine *engine, SdkPoint point, uint32_t amount) {
    const JuiFrame *frame = &engine->frame;
    uint32_t delta = amount & sdk_pack_mask;
    bool back = (amount & sdk_scroll_back) != 0;
    uint32_t index = innermost(frame, point, frame->scroll_count, amount);
    bool handled = index != jui_row_none;
    if (handled) {
        engine->scroll_dev = 0;
        scroll_mark(engine, frame->scrolls[index].node);
    }
    while (index != jui_row_none && delta > 0) {
        uint32_t left = scroll_step(engine, &frame->scrolls[index], delta, back ? scroll_step_back : 0);
        if (left < delta) {
            input_scrolled(engine, frame->scrolls[index].node);
        }
        delta = left;
        index = innermost(frame, point, index, amount);
    }
    return handled;
}

static void catch_motion(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    bool carry = drag->gliding && ios_profile(engine);
    drag->carried = carry ? drag->speed : 0;
    drag->carried_forward = drag->forward;
    drag->start_pull = drag->springing ? unrubber(drag->over, drag->extent) : 0;
    drag->springing = false;
    drag->gliding = false;
}

uint32_t scroll_shifted(JuiDrag *drag, uint32_t offset) {
    int64_t seen = (int64_t)offset + (drag->over < 0 ? drag->over : 0);
    uint32_t place = jui_unsigned_part(seen);
    drag->over = drag->over < 0 ? jui_signed_part(seen - place) : drag->over;
    drag->start = drag->last;
    drag->start_offset = place;
    drag->start_pull = unrubber(drag->over, drag->extent);
    return place;
}

static void grab(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    bool same = jui_frame_stands(&engine->frame, scroll->node, drag->place);
    drag->over = same ? drag->over : 0;
    drag->start_pull = drag->over != 0 ? drag->start_pull : 0;
    engine->scroll_dev = same && scroll->row == 0 && scroll->offset == engine->scroll_fine_offset ? engine->scroll_dev : 0;
    engine->scroll_fine_offset = scroll->offset;
    drag->place = jui_frame_place(&engine->frame, scroll->node);
    drag->axis = scroll->axis;
    drag->extent = scroll_along(scroll->rect.size, scroll->axis);
}

static void hold_at(JuiEngine *engine, const JuiScroll *scroll, SdkPoint point, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    grab(engine, scroll);
    drag->start = scroll_along(point, scroll->axis);
    drag->start_offset = scroll->offset;
    drag->rest = 0;
    drag->last = drag->start;
    jui_velocity_clear(&engine->drag_samples);
    jui_velocity_add(&engine->drag_samples, time, drag->start);
    drag->velocity = 0;
    drag->forward = false;
}

static const JuiScroll *under(const JuiEngine *engine, SdkPoint point, uint32_t way) {
    const JuiFrame *frame = &engine->frame;
    uint32_t index = innermost(frame, point, frame->scroll_count, way);
    return index != jui_row_none ? &frame->scrolls[index] : 0;
}

static const JuiScroll *pressed_on(const JuiEngine *engine, SdkPoint point, bool finger) {
    const JuiFrame *frame = &engine->frame;
    const JuiScroll *moving = finger && jui_engine_gliding(engine) ? scroll_of_place(frame, engine->drag.place) : 0;
    if (moving != 0 && takes(frame, moving, point, any_way)) {
        return moving;
    }
    const JuiScroll *scroll = under(engine, point, any_way);
    return finger ? rows_under(frame, point, scroll) : scroll;
}

void scroll_press(JuiEngine *engine, SdkPoint point, uint64_t time, bool finger) {
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = pressed_on(engine, point, finger);
    drag->dragging = false;
    drag->pressed = scroll != 0;
    drag->undecided = finger;
    drag->motion_clock = time;
    anchor_hold(engine);
    if (scroll == 0) {
        drag->gliding = false;
        return;
    }
    catch_motion(engine);
    hold_at(engine, scroll, point, time);
}

static bool past_slop(const JuiDrag *drag, SdkPoint point) {
    int64_t across = magnitude((int64_t)sdk_left(point) - sdk_left(drag->pan.start));
    int64_t down = magnitude((int64_t)sdk_top(point) - sdk_top(drag->pan.start));
    return across > jui_scroll_slop || down > jui_scroll_slop;
}

static bool goes_on(const JuiEngine *engine, const JuiScroll *scroll, bool back) {
    const JuiDrag *drag = &engine->drag;
    bool pulled = drag->over != 0 && jui_frame_stands(&engine->frame, scroll->node, drag->place);
    return pulled || (back ? scroll->offset > 0 : scroll->offset < jui_scroll_limit(scroll));
}

static const JuiScroll *onward(const JuiEngine *engine, SdkPoint start, uint32_t way, bool back) {
    const JuiFrame *frame = &engine->frame;
    uint32_t first = innermost(frame, start, frame->scroll_count, way);
    uint32_t index = first;
    while (index != jui_row_none && !goes_on(engine, &frame->scrolls[index], back)) {
        index = innermost(frame, start, index, way);
    }
    index = index != jui_row_none ? index : first;
    return index != jui_row_none ? &frame->scrolls[index] : 0;
}

static const JuiScroll *chosen(JuiEngine *engine, SdkPoint point, bool across) {
    SdkPoint start = engine->drag.pan.start;
    bool back = across ? sdk_left(point) > sdk_left(start) : sdk_top(point) > sdk_top(start);
    const JuiScroll *scroll = onward(engine, start, across ? sdk_scroll_sideways : upright, back);
    const JuiScroll *rows = rows_under(&engine->frame, start, across ? under(engine, start, any_way) : scroll);
    if (across) {
        return scroll != 0 ? scroll : rows;
    }
    scroll = rows_open(rows, back) ? rows : scroll;
    return scroll != 0 ? scroll : under(engine, start, any_way);
}

static void decide(JuiEngine *engine, SdkPoint point) {
    JuiDrag *drag = &engine->drag;
    if (!drag->undecided || !past_slop(drag, point)) {
        return;
    }
    bool across = pan_sideways(drag, point);
    const JuiScroll *scroll = chosen(engine, point, across);
    drag->undecided = scroll == 0;
    drag->pan.armed = drag->pan.armed && (across || drag->undecided);
    drag->pressed = scroll != 0;
    if (scroll != 0 && !jui_frame_stands(&engine->frame, scroll->node, drag->place)) {
        drag->carried = 0;
        hold_at(engine, scroll, drag->pan.start, drag->motion_clock);
    }
}

static void pull_past(JuiEngine *engine, const JuiScroll *scroll, int64_t pull) {
    JuiDrag *drag = &engine->drag;
    drag->over = bouncy(engine) ? rubber(pull, drag->extent) : 0;
    scroll_mark(engine, scroll->node);
}

static void follow(JuiEngine *engine, const JuiScroll *scroll, uint32_t position) {
    JuiDrag *drag = &engine->drag;
    int64_t way = (int64_t)drag->last - position;
    drag->last = position;
    if (scroll->row > 0) {
        rows_follow(engine, scroll, way);
        scroll_mark(engine, scroll->node);
        return;
    }
    int64_t wanted = (int64_t)drag->start_offset + drag->start_pull + (int64_t)drag->start - position;
    int64_t limit = jui_scroll_limit(scroll);
    int64_t offset = wanted < 0 ? 0 : (wanted > limit ? limit : wanted);
    anchor_slide(engine, scroll->node, jui_unsigned_part(offset));
    pull_past(engine, scroll, wanted - offset);
}

static void start_drag(JuiDrag *drag, uint32_t position) {
    if (drag->bar_hold) {
        drag->start = position > drag->start ? drag->start + jui_scroll_slop : drag->start - jui_scroll_slop;
        drag->last = drag->start;
    }
    drag->dragging = true;
}

static bool moved_past_slop(const JuiDrag *drag, uint32_t position) {
    uint32_t distance = position > drag->start ? position - drag->start : drag->start - position;
    return distance > jui_scroll_slop;
}

__attribute__((minsize)) bool scroll_move(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    decide(engine, point);
    const JuiScroll *scroll = drag->pressed ? scroll_of_place(&engine->frame, drag->place) : 0;
    uint32_t position = scroll_along(point, drag->axis);
    if (scroll != 0) {
        jui_velocity_add(&engine->drag_samples, time, position);
    }
    if (scroll == 0 || drag->undecided || (!drag->dragging && !moved_past_slop(drag, position))) {
        return false;
    }
    if (engine->press.active) {
        parts_cancel_press(engine);
    }
    jui_effect_end(engine, false);
    start_drag(drag, position);
    follow(engine, scroll, position);
    drag->bar_hold = false;
    return true;
}

static void spring_from(JuiDrag *drag, int64_t place, int64_t speed) {
    drag->springing = true;
    drag->spring_age = 0;
    drag->spring_place = place;
    drag->spring_speed = speed;
    drag->gliding = false;
}

static void fling_ios(JuiEngine *engine, bool dragged) {
    JuiDrag *drag = &engine->drag;
    int64_t outward = drag->forward ? (int64_t)drag->velocity * per_million : -(int64_t)drag->velocity * per_million;
    if (drag->over != 0) {
        spring_from(drag, (int64_t)drag->over * per_million, dragged ? outward : 0);
        return;
    }
    bool same = drag->carried > 0 && drag->carried_forward == drag->forward;
    uint32_t fling = parts_min(drag->velocity, ios_max_speed) * per_mille;
    drag->speed = parts_min(fling + (same ? drag->carried : 0), carried_max_speed * per_mille);
    drag->travel = 0;
    drag->gliding = dragged && !reduced(engine) && drag->velocity >= ios_min_speed;
}

static void fling_spline(JuiEngine *engine, bool dragged) {
    JuiDrag *drag = &engine->drag;
    drag->gliding = dragged && !reduced(engine) && !desktop_profile(engine) && drag->velocity >= android_min_speed;
    JuiFling fling = jui_fling_spline(drag->gliding ? parts_min(drag->velocity, android_max_speed) : 0);
    drag->fling_duration = jui_unsigned_of(fling.duration);
    drag->fling_distance = jui_unsigned_of(fling.distance);
    drag->travelled = 0;
}

static void glide_to_clock(JuiEngine *engine, uint64_t time) {
    if (engine->clock > time) {
        engine->drag.motion_clock = engine->clock - parts_min(jui_unsigned_of(engine->clock - time), first_step_us);
        scroll_tick(engine, engine->clock);
    }
}

bool scroll_release(JuiEngine *engine, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    bool dragged = drag->dragging;
    int64_t estimate = dragged ? jui_velocity_estimate(&engine->drag_samples, time) : 0;
    drag->velocity = parts_min(jui_unsigned_part(magnitude(estimate)), glide_max_speed);
    drag->forward = estimate < 0;
    drag->motion_clock = time;
    if (ios_profile(engine)) {
        fling_ios(engine, dragged);
    } else {
        fling_spline(engine, dragged);
    }
    drag->over = drag->springing ? drag->over : 0;
    drag->carried = 0;
    drag->start_pull = 0;
    drag->dragging = false;
    drag->pressed = false;
    glide_to_clock(engine, time);
    return dragged;
}

static bool spline_glide(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint64_t elapsed = time > drag->motion_clock ? time - drag->motion_clock : 0;
    JuiFling fling = {drag->fling_duration, drag->fling_distance};
    uint32_t travel = jui_unsigned_of(jui_fling_travel(fling, elapsed));
    uint32_t step = travel > drag->travelled ? travel - drag->travelled : 0;
    drag->travelled = travel;
    bool blocked = step > 0 && scroll_step(engine, scroll, step, drag->forward ? 0 : scroll_step_back) > 0;
    return !blocked && elapsed < drag->fling_duration;
}

static void bounce_at_edge(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    int64_t speed = (int64_t)drag->speed * per_mille;
    if (scroll->row == 0 && bouncy(engine) && drag->speed >= bounce_min_speed * per_mille) {
        spring_from(drag, 0, drag->forward ? speed : -speed);
    }
}

static bool ios_glide_step(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    drag->travel += drag->speed;
    uint32_t step = jui_unsigned_of(drag->travel / per_million);
    drag->travel %= per_million;
    bool blocked = step > 0 && scroll_step(engine, scroll, step, drag->forward ? 0 : scroll_step_back) > 0;
    if (blocked) {
        fine_clear(engine);
        bounce_at_edge(engine, scroll);
        return false;
    }
    drag->speed = jui_unsigned_of((uint64_t)drag->speed * ios_keep / per_mille);
    return drag->speed >= ios_stop_speed * per_mille;
}

static int64_t bounded(int64_t place, uint32_t extent) {
    int64_t most = (int64_t)extent * over_percent / hundred * per_million;
    return place > most ? most : (place < -most ? -most : place);
}

static void spring_step(JuiDrag *drag) {
    int64_t pull = spring_rate * spring_rate * drag->spring_place + critical_factor * spring_rate * drag->spring_speed;
    drag->spring_speed -= pull / per_mille;
    drag->spring_place = bounded(drag->spring_place + drag->spring_speed / per_mille, drag->extent);
    drag->spring_age++;
    bool settled = drag->spring_age >= settle_age && magnitude(drag->spring_place) < settle_place;
    drag->springing = !settled;
    drag->over = settled ? 0 : jui_signed_part(drag->spring_place / per_million);
}

static void glide_one(JuiEngine *engine, const JuiScroll *scroll) {
    if (engine->drag.gliding && ios_profile(engine)) {
        engine->drag.gliding = ios_glide_step(engine, scroll);
    }
    if (engine->drag.springing) {
        spring_step(&engine->drag);
    }
}

__attribute__((noinline)) bool jui_engine_gliding(const JuiEngine *engine) {
    return engine->drag.gliding || engine->drag.springing;
}

static void keep_with(JuiDrag *drag, bool shown) {
    drag->gliding = drag->gliding && shown;
    drag->springing = drag->springing && shown;
    drag->over = shown || drag->dragging ? drag->over : 0;
}

static uint32_t due_steps(JuiDrag *drag, uint64_t time) {
    uint64_t due = time > drag->motion_clock ? (time - drag->motion_clock) / per_mille : 0;
    drag->motion_clock += due * per_mille;
    return jui_unsigned_of(due);
}

static void forget_stall(JuiEngine *engine, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint64_t shown = engine->clock > drag->motion_clock ? engine->clock : drag->motion_clock;
    if (jui_engine_gliding(engine) && time > shown + longest_step_us) {
        drag->motion_clock += time - shown - longest_step_us;
    }
}

__attribute__((minsize)) void scroll_tick(JuiEngine *engine, uint64_t time) {
    forget_stall(engine, time);
    engine->clock = time;
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = jui_engine_gliding(engine) ? scroll_of_place(&engine->frame, drag->place) : 0;
    keep_with(drag, scroll != 0);
    if (drag->gliding && !ios_profile(engine)) {
        drag->gliding = spline_glide(engine, scroll, time);
    }
    uint32_t steps = ios_profile(engine) ? due_steps(drag, time) : 0;
    for (uint32_t i = 0; i < steps && jui_engine_gliding(engine); i++) {
        glide_one(engine, scroll);
    }
    if (ios_profile(engine) && scroll != 0 && scroll->row == 0) {
        uint32_t rem_us = drag->gliding && time > drag->motion_clock ? jui_unsigned_of(time - drag->motion_clock) : 0;
        fine_show(engine, scroll, jui_unsigned_of(drag->travel) + (drag->speed >> 3) * rem_us / 125);
    }
    if (scroll != 0) {
        scroll_mark(engine, scroll->node);
        input_scrolled(engine, scroll->node);
    }
}

bool jui_engine_animating(const JuiEngine *engine) {
    return jui_engine_gliding(engine) || engine->frame.ways.moving || engine->wake_at != 0 || jui_scroll_bar_fading(engine);
}
