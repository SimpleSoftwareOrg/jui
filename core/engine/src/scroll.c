#include "glide.h"

enum {
    glide_max_speed = 20000,
    series_fade = 15,
    series_left = 2,
    series_rest_us = 200000,
    rubber_percent = 55,
    rubber_end = 64,
    hundred = 100,
    any_way = 0,
    upright = 1,
    sample_parts = glide_raw_parts * jui_velocity_sub,
    travel_whole = 1 << 16
};

__attribute__((noinline)) int64_t glide_magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static int64_t rubber(int64_t pull, uint32_t extent) {
    int64_t size = rubber_percent * glide_magnitude(pull);
    int64_t shown = extent > 0 ? size * extent / (size / glide_million + hundred * (int64_t)extent) : 0;
    return pull < 0 ? -shown : shown;
}

static int64_t unrubber(int64_t past, uint32_t extent) {
    int64_t size = glide_magnitude(past);
    int64_t left = rubber_percent * ((int64_t)extent * glide_million - size) / glide_million;
    int64_t least = extent / rubber_end + 1;
    int64_t pull = hundred * (int64_t)extent * size / (left > least ? left : least);
    return past < 0 ? -pull : pull;
}

static void hold_from(JuiEngine *engine, uint32_t raw) {
    JuiDrag *drag = &engine->drag;
    int64_t pull = drag->over != 0 ? unrubber(glide_exact(engine, drag->over), drag->extent) : 0;
    drag->start_pull = pull / glide_million;
    drag->start = raw + (uint32_t)(drag->over != 0 ? glide_part(engine, pull % glide_million) : drag->fine);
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
    drag->carried_forward = drag->forward;
    drag->flicks = drag->gliding && drag->speed > drag->velocity * drag->gain / series_fade * series_left ? drag->flicks : 0;
    drag->travelled = 0;
    drag->springing = false;
    drag->gliding = false;
}

uint32_t scroll_shifted(JuiEngine *engine, uint32_t offset) {
    JuiDrag *drag = &engine->drag;
    uint32_t place = offset;
    if (drag->over < 0) {
        int64_t seen = glide_exact(engine, (int64_t)offset + drag->over);
        place = jui_unsigned_part(seen / glide_million);
        glide_past(engine, seen < 0 ? seen : 0);
        drag->fine = seen < 0 ? drag->fine : glide_part(engine, seen % glide_million);
    }
    drag->start_offset = place;
    hold_from(engine, drag->last_raw);
    return place;
}

void glide_rest(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    int32_t drawn = drag->over == 0 ? jui_frame_drawn(drag->fine) : 0;
    bool next = drag->forward || drawn * glide_raw_parts >= (int32_t)engine->scale;
    const JuiScroll *scroll = drawn < 0 || (drawn > 0 && next) ? scroll_of_place(&engine->frame, drag->place) : 0;
    if (scroll != 0) {
        uint32_t left = scroll_step(engine, scroll, 1, drawn > 0 ? 0 : scroll_step_back);
        (void)left;
    }
    drag->fine = 0;
}

static void grab(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    if (!jui_frame_stands(&engine->frame, scroll->node, drag->place)) {
        glide_rest(engine);
        drag->over = 0;
        drag->flicks = 0;
    }
    drag->place = jui_frame_place(&engine->frame, scroll->node);
    drag->axis = scroll->axis;
    drag->extent = scroll_along(scroll->rect.size, scroll->axis);
}

static uint32_t raw_of(const JuiEngine *engine, uint32_t place) {
    return place * glide_scale(engine) / glide_raw_parts;
}

static void sample(JuiEngine *engine, uint32_t raw, uint64_t time) {
    uint32_t place = raw * sample_parts / glide_scale(engine);
    if (glide_ios(engine)) {
        jui_velocity_told(&engine->drag_samples, time, place);
    } else {
        jui_velocity_add(&engine->drag_samples, time, place);
    }
}

static void hold_at(JuiEngine *engine, const JuiScroll *scroll, uint32_t raw, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    grab(engine, scroll);
    drag->fine = scroll->fine;
    hold_from(engine, raw);
    drag->last_raw = raw;
    drag->start_offset = scroll->offset;
    drag->rest = 0;
    drag->last = raw * glide_raw_parts / glide_scale(engine);
    jui_velocity_clear(&engine->drag_samples);
    sample(engine, raw, time);
    drag->velocity = 0;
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
        if (!drag->springing) {
            glide_rest(engine);
        }
        drag->gliding = false;
        return;
    }
    catch_motion(engine);
    hold_at(engine, scroll, drag->raw[scroll->axis], time);
}

static bool past_slop(const JuiDrag *drag, SdkPoint point) {
    int64_t across = glide_magnitude((int64_t)sdk_left(point) - sdk_left(drag->pan.start));
    int64_t down = glide_magnitude((int64_t)sdk_top(point) - sdk_top(drag->pan.start));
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
        hold_at(engine, scroll, raw_of(engine, scroll_along(drag->pan.start, scroll->axis)), drag->motion_clock);
    }
}

static int64_t within(JuiEngine *engine, int64_t wanted, uint32_t limit) {
    JuiDrag *drag = &engine->drag;
    int64_t exact = glide_exact(engine, wanted);
    int64_t most = (int64_t)limit * glide_million;
    int64_t inside = exact < 0 ? 0 : (exact > most ? most : exact);
    drag->over = 0;
    if (exact != inside) {
        glide_past(engine, glide_bouncy(engine) ? rubber(exact - inside, drag->extent) : 0);
    }
    return inside / glide_million;
}

static int64_t pulled(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    uint32_t raw = drag->raw[drag->axis];
    uint32_t scale = glide_scale(engine);
    uint32_t travel = (drag->start - raw) * glide_raw_parts + scale * travel_whole;
    if (raw != drag->last_raw) {
        drag->forward = raw < drag->last_raw;
    }
    drag->last_raw = raw;
    drag->fine = (int32_t)(travel % scale / glide_raw_parts);
    return (int64_t)(travel / scale) - travel_whole;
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
    int64_t wanted = (int64_t)drag->start_offset + drag->start_pull + pulled(engine);
    anchor_slide(engine, scroll->node, jui_unsigned_part(within(engine, wanted, jui_scroll_limit(scroll))));
    scroll_mark(engine, scroll->node);
}

static uint32_t slop_of(const JuiEngine *engine) {
    return glide_ios(engine) ? ios_slop : jui_scroll_slop;
}

static void start_drag(JuiEngine *engine, uint32_t raw) {
    JuiDrag *drag = &engine->drag;
    if (drag->bar_hold || (glide_ios(engine) && !drag->dragging)) {
        bool down = (int32_t)(raw - drag->start) > 0;
        uint32_t slop = down ? slop_of(engine) : 0u - slop_of(engine);
        drag->start += slop * (glide_scale(engine) / glide_raw_parts);
        drag->last += slop;
    }
    drag->dragging = true;
}

static bool moved_past_slop(const JuiEngine *engine, uint32_t raw) {
    uint32_t slop = raw_of(engine, slop_of(engine)) - (glide_ios(engine) ? 1 : 0);
    return raw - engine->drag.start + slop > slop + slop;
}

static bool series_on(JuiEngine *engine, uint32_t position, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    int32_t way = (int32_t)(scroll_along(drag->pan.start, drag->axis) - position);
    way = drag->carried_forward ? way : -way;
    drag->travelled = way > (int32_t)drag->travelled ? (uint32_t)way : drag->travelled;
    bool turned = way + ios_slop <= (int32_t)drag->travelled;
    return !turned && (drag->dragging || time <= engine->press.down + series_rest_us);
}

__attribute__((minsize)) bool scroll_move(JuiEngine *engine, SdkPoint point, uint64_t time, bool between) {
    JuiDrag *drag = &engine->drag;
    decide(engine, point);
    const JuiScroll *scroll = drag->pressed ? scroll_of_place(&engine->frame, drag->place) : 0;
    uint32_t position = scroll_along(point, drag->axis);
    uint32_t raw = drag->raw[drag->axis];
    if (scroll != 0 && !(between && glide_ios(engine))) {
        sample(engine, raw, time);
    }
    if (scroll == 0 || drag->undecided || (!drag->dragging && !moved_past_slop(engine, raw))) {
        return false;
    }
    parts_cancel_press(engine);
    drag->flicks = series_on(engine, position, time) ? drag->flicks : 0;
    start_drag(engine, raw);
    follow(engine, scroll, position);
    drag->bar_hold = false;
    return true;
}

bool scroll_release(JuiEngine *engine, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    bool dragged = drag->dragging;
    int64_t estimate = 0;
    if (dragged) {
        estimate = glide_ios(engine) ? jui_velocity_ios(&engine->drag_samples, time) : jui_velocity_estimate(&engine->drag_samples, time);
    }
    drag->velocity = parts_min(jui_unsigned_part(glide_magnitude(estimate)), glide_max_speed);
    drag->forward = estimate != 0 ? estimate < 0 : drag->forward;
    drag->motion_clock = time;
    if (!glide_fling(engine, dragged) && !drag->springing) {
        glide_rest(engine);
    }
    drag->start_pull = 0;
    drag->dragging = false;
    drag->pressed = false;
    glide_to_clock(engine, time);
    return dragged;
}
