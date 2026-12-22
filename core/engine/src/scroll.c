#include "parts.h"

enum {
    glide_cap_ms = 100,
    android_min_speed = 50,
    android_max_speed = 8000,
    glide_max_speed = 20000,
    per_mille = 1000,
    per_million = 1000000,
    word_bits = 32,
    ios_keep = 998,
    ios_min_speed = 50,
    ios_stop_speed = 20,
    ios_max_speed = 8000,
    carried_max_speed = 24000,
    bounce_min_speed = 60,
    rubber_percent = 55,
    hundred = 100,
    over_percent = 30,
    spring_rate = 12,
    settle_place = 500000,
    settle_age = 50,
    critical_factor = 2
};

static uint32_t narrow(uint64_t value) {
    uint32_t result = 0;
    for (uint32_t bit = word_bits; bit > 0; bit--) {
        uint64_t weight = (uint64_t)1 << (bit - 1);
        if (value >= weight) {
            result |= (uint32_t)1 << (bit - 1);
            value -= weight;
        }
    }
    return result;
}

static bool ios_profile(const JuiEngine *engine) {
    return engine->preferences_record.scroll == records_scroll_ios;
}

static bool desktop_profile(const JuiEngine *engine) {
    return engine->preferences_record.scroll == records_scroll_desktop;
}

static bool reduced(const JuiEngine *engine) {
    return engine->preferences_record.motion == records_motion_reduced;
}

static bool bouncy(const JuiEngine *engine) {
    return ios_profile(engine) && !reduced(engine);
}

static int64_t magnitude(int64_t value) {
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

static uint32_t along(uint32_t packed, uint32_t axis) {
    return axis == sdk_axis_horizontal ? packed >> sdk_pack_shift : packed & sdk_pack_mask;
}

const JuiScroll *scroll_of_row(const JuiFrame *frame, uint32_t row) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        if (frame->row[frame->scrolls[i].node] == row) {
            return &frame->scrolls[i];
        }
    }
    return 0;
}

static uint32_t move(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, bool back) {
    uint32_t row = engine->frame.row[scroll->node];
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t current = parts_min(jui_component_state(&engine->tables, row), limit);
    uint32_t step = back ? parts_min(delta, current) : parts_min(delta, limit - current);
    jui_component_set_state(&engine->tables, row, back ? current - step : current + step);
    return delta - step;
}

uint32_t scroll_by(JuiEngine *engine, const JuiScroll *scroll, uint32_t delta, bool back) {
    return move(engine, scroll, delta, back);
}

void scroll_mark(JuiEngine *engine, uint32_t row) {
    JuiDrag *drag = &engine->drag;
    bool shown = drag->bar_seen && drag->moved_row == row && jui_scroll_bar_fading(engine);
    drag->shown_at = shown ? drag->shown_at : engine->clock;
    drag->bar_seen = true;
    drag->moved_row = row;
    drag->moved_at = engine->clock;
}

static bool takes(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point, uint32_t amount) {
    bool sideways = (amount & sdk_scroll_sideways) != 0;
    bool fits = amount == 0 || sideways == (scroll->axis == sdk_axis_horizontal);
    SdkPoint inner = point;
    return fits && jui_scroll_point(frame, scroll, point, &inner) && jui_scroll_limit(scroll) > 0;
}

static uint32_t innermost(const JuiFrame *frame, SdkPoint point, uint32_t below, uint32_t amount) {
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

bool scroll_wheel(JuiEngine *engine, SdkPoint point, uint32_t amount) {
    const JuiFrame *frame = &engine->frame;
    uint32_t delta = amount & sdk_pack_mask;
    bool back = (amount & sdk_scroll_back) != 0;
    uint32_t index = innermost(frame, point, frame->scroll_count, amount);
    bool handled = index != jui_row_none;
    if (handled) {
        scroll_mark(engine, frame->row[frame->scrolls[index].node]);
    }
    while (index != jui_row_none && delta > 0) {
        delta = move(engine, &frame->scrolls[index], delta, back);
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

static void grab(JuiDrag *drag, const JuiScroll *scroll, uint32_t row) {
    drag->over = drag->row == row ? drag->over : 0;
    drag->start_pull = drag->over != 0 ? drag->start_pull : 0;
    drag->row = row;
    drag->axis = scroll->axis;
    drag->extent = along(scroll->rect.size, scroll->axis);
}

void scroll_press(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint32_t index = innermost(&engine->frame, point, engine->frame.scroll_count, 0);
    drag->dragging = false;
    drag->pressed = index != jui_row_none;
    if (index == jui_row_none) {
        drag->gliding = false;
        return;
    }
    catch_motion(engine);
    const JuiScroll *scroll = &engine->frame.scrolls[index];
    grab(drag, scroll, engine->frame.row[scroll->node]);
    drag->start = along(point, scroll->axis);
    drag->start_offset = scroll->offset;
    drag->last = drag->start;
    jui_velocity_clear(&engine->drag_samples);
    jui_velocity_add(&engine->drag_samples, time, drag->start);
    drag->velocity = 0;
    drag->forward = false;
}

static void pull_past(JuiEngine *engine, int64_t pull) {
    JuiDrag *drag = &engine->drag;
    drag->over = bouncy(engine) ? rubber(pull, drag->extent) : 0;
    scroll_mark(engine, drag->row);
}

static void follow(JuiEngine *engine, const JuiScroll *scroll, uint32_t position) {
    JuiDrag *drag = &engine->drag;
    drag->last = position;
    int64_t wanted = (int64_t)drag->start_offset + drag->start_pull + (int64_t)drag->start - position;
    int64_t limit = jui_scroll_limit(scroll);
    int64_t offset = wanted < 0 ? 0 : (wanted > limit ? limit : wanted);
    jui_component_set_state(&engine->tables, drag->row, jui_unsigned_part(offset));
    pull_past(engine, wanted - offset);
}

bool scroll_move(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = drag->pressed ? scroll_of_row(&engine->frame, drag->row) : 0;
    uint32_t position = along(point, drag->axis);
    uint32_t distance = position > drag->start ? position - drag->start : drag->start - position;
    if (scroll != 0) {
        jui_velocity_add(&engine->drag_samples, time, position);
    }
    if (scroll == 0 || (!drag->dragging && distance <= jui_scroll_slop)) {
        return false;
    }
    if (!drag->dragging) {
        parts_cancel_press(engine);
    }
    drag->dragging = true;
    follow(engine, scroll, position);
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
    drag->fling_duration = narrow(fling.duration);
    drag->fling_distance = narrow(fling.distance);
    drag->travelled = 0;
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
    return dragged;
}

static bool spline_glide(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint64_t elapsed = time > drag->motion_clock ? time - drag->motion_clock : 0;
    JuiFling fling = {drag->fling_duration, drag->fling_distance};
    uint32_t travel = narrow(jui_fling_travel(fling, elapsed));
    uint32_t step = travel > drag->travelled ? travel - drag->travelled : 0;
    drag->travelled = travel;
    bool blocked = step > 0 && move(engine, scroll, step, !drag->forward) > 0;
    return !blocked && elapsed < drag->fling_duration;
}

static void bounce_at_edge(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    int64_t speed = (int64_t)drag->speed * per_mille;
    if (bouncy(engine) && drag->speed >= bounce_min_speed * per_mille) {
        spring_from(drag, 0, drag->forward ? speed : -speed);
    }
}

static bool ios_glide_step(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    drag->travel += drag->speed;
    uint32_t step = narrow(drag->travel / per_million);
    drag->travel %= per_million;
    bool blocked = step > 0 && move(engine, scroll, step, !drag->forward) > 0;
    if (blocked) {
        bounce_at_edge(engine);
        return false;
    }
    drag->speed = narrow((uint64_t)drag->speed * ios_keep / per_mille);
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

static bool moving(const JuiDrag *drag) {
    return drag->gliding || drag->springing;
}

static void keep_with(JuiDrag *drag, bool shown) {
    drag->gliding = drag->gliding && shown;
    drag->springing = drag->springing && shown;
    drag->over = shown || drag->dragging ? drag->over : 0;
}

static uint32_t due_steps(JuiDrag *drag, uint64_t time) {
    uint64_t due = time > drag->motion_clock ? (time - drag->motion_clock) / per_mille : 0;
    drag->motion_clock += due * per_mille;
    return parts_min(narrow(due), glide_cap_ms);
}

void scroll_tick(JuiEngine *engine, uint64_t time) {
    engine->clock = time;
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = moving(drag) ? scroll_of_row(&engine->frame, drag->row) : 0;
    keep_with(drag, scroll != 0);
    if (drag->gliding && !ios_profile(engine)) {
        drag->gliding = spline_glide(engine, scroll, time);
    }
    uint32_t steps = ios_profile(engine) ? due_steps(drag, time) : 0;
    for (uint32_t i = 0; i < steps && moving(drag); i++) {
        glide_one(engine, scroll);
    }
    if (scroll != 0) {
        scroll_mark(engine, drag->row);
    }
}

bool jui_engine_animating(const JuiEngine *engine) {
    return engine->drag.gliding || engine->drag.springing || engine->long_press.armed || engine->wake_at != 0 || jui_scroll_bar_fading(engine);
}

static const JuiScroll *container_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t depth = 0; node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        const JuiScroll *scroll = jui_frame_scroll_of(frame, node);
        if (scroll != 0) {
            return scroll;
        }
        node = frame->parent[node];
    }
    return 0;
}

static const JuiScroll *keyed_container(const JuiEngine *engine) {
    uint32_t index = parts_focused_target(engine);
    const JuiScroll *scroll = index != jui_row_none ? container_of(&engine->frame, engine->frame.targets[index].node) : 0;
    return scroll != 0 || engine->frame.scroll_count == 0 ? scroll : &engine->frame.scrolls[0];
}

static uint32_t key_step(uint32_t key, uint32_t page, bool *back) {
    *back = key == sdk_key_page_up || key == sdk_key_up || key == sdk_key_home;
    switch (key) {
    case sdk_key_page_up:
    case sdk_key_page_down: return page;
    case sdk_key_up:
    case sdk_key_down: return jui_scroll_line;
    case sdk_key_home:
    case sdk_key_end: return UINT32_MAX;
    default: return 0;
    }
}

bool scroll_key(JuiEngine *engine, uint32_t key) {
    const JuiScroll *scroll = keyed_container(engine);
    uint32_t view = scroll != 0 ? along(scroll->rect.size, scroll->axis) : 0;
    bool back = false;
    uint32_t step = key_step(key, view > jui_scroll_line ? view - jui_scroll_line : view, &back);
    if (scroll == 0 || step == 0) {
        return false;
    }
    uint32_t left = move(engine, scroll, step, back);
    (void)left;
    return true;
}

static uint32_t reveal_step(uint32_t top, uint32_t bottom, uint32_t view_top, uint32_t view_bottom) {
    return parts_min(bottom - view_bottom, top - view_top);
}

static void reveal_rect(JuiEngine *engine, const JuiScroll *scroll, JuiRect rect) {
    uint32_t top = along(rect.point, scroll->axis);
    uint32_t bottom = top + along(rect.size, scroll->axis);
    uint32_t view_top = along(scroll->rect.point, scroll->axis) + scroll->remainder;
    uint32_t view_bottom = view_top + along(scroll->rect.size, scroll->axis);
    uint32_t left = 0;
    if (top < view_top) {
        left = move(engine, scroll, view_top - top, true);
    } else if (bottom > view_bottom) {
        left = move(engine, scroll, reveal_step(top, bottom, view_top, view_bottom), false);
    }
    (void)left;
}

void scroll_reveal(JuiEngine *engine, uint32_t index) {
    const JuiFrame *frame = &engine->frame;
    JuiRect rect = frame->targets[index].rect;
    const JuiScroll *scroll = container_of(frame, frame->targets[index].node);
    for (uint32_t depth = 0; scroll != 0 && depth < jui_frame_level_cap; depth++) {
        reveal_rect(engine, scroll, rect);
        rect = scroll->rect;
        scroll = container_of(frame, frame->parent[scroll->node]);
    }
}

static bool spans_meet(int64_t start, int64_t extent, int64_t other_start, int64_t other_extent) {
    return start < other_start + other_extent && other_start < start + extent;
}

static bool seen_rects_meet(JuiRect first, JuiShift moved, JuiRect second, JuiShift other) {
    int64_t left = (int64_t)sdk_left(first.point) - moved.across;
    int64_t top = (int64_t)sdk_top(first.point) - moved.down;
    int64_t other_left = (int64_t)sdk_left(second.point) - other.across;
    int64_t other_top = (int64_t)sdk_top(second.point) - other.down;
    bool across = spans_meet(left, sdk_width(first.size), other_left, sdk_width(second.size));
    return across && spans_meet(top, sdk_height(first.size), other_top, sdk_height(second.size));
}

bool scroll_target_shown(const JuiEngine *engine, uint32_t index) {
    const JuiFrame *frame = &engine->frame;
    const JuiTarget *target = &frame->targets[index];
    JuiShift moved = jui_frame_content_shift(frame, target->node);
    JuiShift still = {0, 0};
    JuiRect screen = {sdk_point(0, 0), engine->viewport};
    bool shown = seen_rects_meet(target->rect, moved, screen, still);
    uint32_t node = target->node;
    for (uint32_t depth = 0; shown && node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        node = frame->parent[node];
        const JuiScroll *scroll = node < frame->nodes ? jui_frame_scroll_of(frame, node) : 0;
        shown = scroll == 0 || seen_rects_meet(target->rect, moved, scroll->rect, jui_frame_content_shift(frame, node));
    }
    return shown;
}

static uint32_t seen_place(uint32_t place, const JuiScroll *scroll, uint32_t offset) {
    int64_t seen = (int64_t)place - scroll->remainder - offset + scroll->offset;
    return parts_min(jui_unsigned_part(seen), sdk_pack_mask);
}

static JuiRect seen_from(const JuiScroll *scroll, JuiRect rect, uint32_t offset) {
    uint32_t left = sdk_left(rect.point);
    uint32_t top = sdk_top(rect.point);
    bool across = scroll->axis == sdk_axis_horizontal;
    rect.point = sdk_point(across ? seen_place(left, scroll, offset) : left, across ? top : seen_place(top, scroll, offset));
    return rect;
}

static JuiRect caret_or_field(const JuiFrame *frame) {
    uint32_t node = frame->editor_node < frame->nodes ? frame->editor_node : 0;
    JuiRect field = {frame->point[node], frame->size[node]};
    return sdk_height(frame->caret_rect.size) > 0 ? frame->caret_rect : field;
}

bool scroll_reveal_caret(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    JuiRect rect = caret_or_field(frame);
    bool due = engine->focus.caret_reveal && sdk_height(rect.size) > 0 && jui_frame_editor_at(engine, frame->editor_node);
    engine->focus.caret_reveal = false;
    const JuiScroll *scroll = due ? container_of(frame, frame->editor_node) : 0;
    bool moved = false;
    for (uint32_t depth = 0; scroll != 0 && depth < jui_frame_level_cap; depth++) {
        uint32_t row = frame->row[scroll->node];
        reveal_rect(engine, scroll, rect);
        uint32_t offset = jui_component_state(&engine->tables, row);
        moved = moved || offset != scroll->offset;
        rect = seen_from(scroll, rect, offset);
        scroll = container_of(frame, frame->parent[scroll->node]);
    }
    return moved;
}
