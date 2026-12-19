#include "parts.h"

enum {
    glide_cap_ms = 100,
    glide_min_speed = 100,
    glide_stop_speed = 20,
    glide_max_speed = 20000,
    glide_keep = 997,
    per_mille = 1000,
    per_million = 1000000,
    word_bits = 32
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

static uint32_t along(uint32_t packed, uint32_t axis) {
    return axis == sdk_axis_horizontal ? packed >> sdk_pack_shift : packed & sdk_pack_mask;
}

static const JuiScroll *scroll_by_row(const JuiFrame *frame, uint32_t row) {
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

static uint32_t innermost(const JuiFrame *frame, SdkPoint point, uint32_t below) {
    for (uint32_t i = below; i > 0; i--) {
        if (parts_inside(frame->scrolls[i - 1].rect, point) && jui_scroll_limit(&frame->scrolls[i - 1]) > 0) {
            return i - 1;
        }
    }
    return jui_row_none;
}

bool scroll_wheel(JuiEngine *engine, SdkPoint point, uint32_t amount) {
    const JuiFrame *frame = &engine->frame;
    uint32_t delta = amount & sdk_pack_mask;
    bool back = (amount >> sdk_pack_shift) != 0;
    uint32_t index = innermost(frame, point, frame->scroll_count);
    bool handled = index != jui_row_none;
    while (index != jui_row_none && delta > 0) {
        delta = move(engine, &frame->scrolls[index], delta, back);
        index = innermost(frame, point, index);
    }
    return handled;
}

void scroll_press(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint32_t index = innermost(&engine->frame, point, engine->frame.scroll_count);
    drag->gliding = false;
    drag->dragging = false;
    drag->pressed = index != jui_row_none;
    if (index == jui_row_none) {
        return;
    }
    const JuiScroll *scroll = &engine->frame.scrolls[index];
    drag->row = engine->frame.row[scroll->node];
    drag->axis = scroll->axis;
    drag->start = along(point, scroll->axis);
    drag->start_offset = scroll->offset;
    drag->last = drag->start;
    drag->last_time = time;
    drag->velocity = 0;
    drag->forward = false;
}

static void track(JuiDrag *drag, uint32_t position, uint64_t time) {
    uint64_t elapsed = time > drag->last_time ? time - drag->last_time : 0;
    uint32_t distance = position > drag->last ? position - drag->last : drag->last - position;
    if (elapsed > 0) {
        drag->velocity = parts_min(narrow((uint64_t)distance * per_million / elapsed), glide_max_speed);
        drag->forward = position < drag->last;
    }
    drag->last = position;
    drag->last_time = time;
}

bool scroll_move(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    const JuiScroll *scroll = drag->pressed ? scroll_by_row(&engine->frame, drag->row) : 0;
    uint32_t position = along(point, drag->axis);
    uint32_t distance = position > drag->start ? position - drag->start : drag->start - position;
    if (scroll == 0 || (!drag->dragging && distance <= jui_scroll_slop)) {
        return false;
    }
    if (!drag->dragging) {
        parts_cancel_press(engine);
    }
    drag->dragging = true;
    track(drag, position, time);
    jui_component_set_state(&engine->tables, drag->row, drag->start_offset);
    uint32_t left = move(engine, scroll, distance, position > drag->start);
    (void)left;
    return true;
}

bool scroll_release(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    bool dragged = drag->dragging;
    drag->gliding = dragged && drag->velocity >= glide_min_speed;
    drag->remainder = 0;
    drag->dragging = false;
    drag->pressed = false;
    return dragged;
}

static bool glide_step(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    drag->remainder += drag->velocity;
    uint32_t step = drag->remainder / per_mille;
    drag->remainder %= per_mille;
    bool blocked = step > 0 && move(engine, scroll, step, !drag->forward) == step;
    drag->velocity = drag->velocity * glide_keep / per_mille;
    return !blocked && drag->velocity >= glide_stop_speed;
}

void scroll_tick(JuiEngine *engine, uint64_t time) {
    uint64_t elapsed = time > engine->clock && engine->clock > 0 ? time - engine->clock : 0;
    engine->clock = time;
    const JuiScroll *scroll = engine->drag.gliding ? scroll_by_row(&engine->frame, engine->drag.row) : 0;
    uint32_t steps = parts_min(narrow(elapsed / per_mille), glide_cap_ms);
    engine->drag.gliding = scroll != 0;
    for (uint32_t i = 0; i < steps && engine->drag.gliding; i++) {
        engine->drag.gliding = glide_step(engine, scroll);
    }
}

bool jui_engine_animating(const JuiEngine *engine) {
    return engine->drag.gliding || engine->long_press.armed || engine->wake_at != 0;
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
    uint32_t extent = bottom - top;
    uint32_t over = bottom - view_bottom;
    uint32_t whole = extent > 0 ? (over + extent - 1) / extent * extent : over;
    return parts_min(whole, top - view_top);
}

void scroll_reveal(JuiEngine *engine, uint32_t index) {
    const JuiTarget *target = &engine->frame.targets[index];
    const JuiScroll *scroll = container_of(&engine->frame, target->node);
    if (scroll == 0) {
        return;
    }
    uint32_t top = along(target->rect.point, scroll->axis);
    uint32_t bottom = top + along(target->rect.size, scroll->axis);
    uint32_t view_top = along(scroll->rect.point, scroll->axis);
    uint32_t view_bottom = view_top + along(scroll->rect.size, scroll->axis);
    uint32_t left = 0;
    if (top < view_top) {
        left = move(engine, scroll, view_top - top, true);
    } else if (bottom > view_bottom) {
        left = move(engine, scroll, reveal_step(top, bottom, view_top, view_bottom), false);
    }
    (void)left;
}
