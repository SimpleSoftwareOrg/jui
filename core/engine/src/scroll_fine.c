#include "parts.h"

enum {
    per_mille = 1000,
    per_million = 1000000,
    ios_keep = 998,
    ios_stop_speed = 20,
    halves = 2,
    fine_shift_bits = 6,
    rem_shift = 3,
    rem_div = per_mille >> rem_shift,
    raw_per_css_scale = jui_scale_unit / jui_pointer_unit,
    fine_unit = (jui_scale_unit >> fine_shift_bits) * per_million,
    fine_half = fine_unit / halves,
    sample_raw_cap = (1u << 24) - 1
};

static uint32_t scale_of(const JuiEngine *engine) {
    return engine->scale > 0 ? engine->scale : jui_scale_unit;
}

__attribute__((minsize)) uint32_t scroll_fine_sample(const JuiEngine *engine, uint32_t position, int32_t raw) {
    if (!scroll_fine_active(engine)) {
        return position;
    }
    uint32_t clamped = raw > 0 ? ((uint32_t)raw < sample_raw_cap ? (uint32_t)raw : sample_raw_cap) : 0;
    return clamped * (raw_per_css_scale * jui_velocity_sub) / scale_of(engine);
}

__attribute__((noinline, minsize)) int32_t scroll_fine_sub_of(const JuiEngine *engine, const JuiScroll *scroll) {
    uint32_t scrolled = jui_frame_scrolled(engine, scroll->node);
    if (scroll->row != 0 || scrolled != engine->scroll_fine_offset || engine->scroll_dev == 0 || !scroll_fine_active(engine)) {
        return 0;
    }
    return engine->scroll_dev * fine_unit / (int32_t)(scale_of(engine) >> fine_shift_bits);
}

__attribute__((noinline, minsize)) static bool step_blocked(JuiEngine *engine, const JuiScroll *scroll, uint32_t step, bool forward) {
    return step > 0 && scroll_step(engine, scroll, step, forward ? 0 : scroll_step_back) > 0;
}

__attribute__((noinline, minsize)) bool scroll_fine_show(JuiEngine *engine, const JuiScroll *scroll, uint32_t mag, bool forward) {
    uint32_t scrolled = jui_frame_scrolled(engine, scroll->node);
    uint32_t scale = scale_of(engine);
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t room = forward ? (limit > scrolled ? limit - scrolled : 0) : scrolled;
    uint32_t dev = scale > jui_scale_unit && scroll->row == 0 && room > 0 ? ((mag >> fine_shift_bits) * scale + fine_half) / fine_unit : 0;
    bool carry = dev * jui_scale_unit >= scale && room > 0;
    if (carry) {
        (void)step_blocked(engine, scroll, 1, forward);
        scrolled = jui_frame_scrolled(engine, scroll->node);
    }
    engine->scroll_fine_offset = scrolled;
    engine->scroll_dev = carry ? 0 : (forward ? (int32_t)dev : -(int32_t)dev);
    return carry;
}

__attribute__((noinline, minsize)) void scroll_fine_settle(JuiEngine *engine, const JuiScroll *scroll, bool forward) {
    bool same = scroll != 0 && scroll->row == 0 && jui_frame_scrolled(engine, scroll->node) == engine->scroll_fine_offset;
    if (same && ((engine->scroll_dev > 0 && forward) || (engine->scroll_dev < 0 && !forward))) {
        (void)step_blocked(engine, scroll, 1, forward);
    }
    scroll_fine_clear(engine);
}

__attribute__((noinline, minsize)) static bool advance_ios(JuiEngine *engine, const JuiScroll *scroll, int32_t pending, bool show) {
    JuiDrag *drag = &engine->drag;
    if (pending < 0) {
        if (show) {
            (void)scroll_fine_show(engine, scroll, pending > -per_million ? jui_unsigned_part(-pending) : 0, !drag->forward);
        }
        return true;
    }
    uint32_t step = (uint32_t)pending / per_million;
    if (step_blocked(engine, scroll, step, drag->forward)) {
        scroll_fine_clear(engine);
        scroll_bounce(engine, scroll);
        return false;
    }
    drag->travel -= (int32_t)(step * per_million);
    if (show && scroll_fine_show(engine, scroll, (uint32_t)pending % per_million, drag->forward)) {
        drag->travel -= per_million;
    }
    return true;
}

__attribute__((noinline, minsize)) static void spline_show(JuiEngine *engine, const JuiScroll *scroll, uint32_t milli) {
    JuiDrag *drag = &engine->drag;
    uint32_t base = drag->travelled * per_mille;
    if (scroll->row == 0 && milli >= base) {
        drag->travelled += scroll_fine_show(engine, scroll, (milli - base) * per_mille, drag->forward) ? 1 : 0;
    }
}

__attribute__((noinline, minsize)) bool scroll_fine_spline(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    uint32_t elapsed = time > drag->motion_clock ? jui_unsigned_of(time - drag->motion_clock) : 0;
    uint32_t milli = jui_unsigned_of(jui_fling_travel_milli((JuiFling){drag->fling_duration, drag->fling_distance}, elapsed));
    uint32_t travel = milli / per_mille;
    uint32_t step = travel > drag->travelled ? travel - drag->travelled : 0;
    drag->travelled += step;
    bool blocked = step_blocked(engine, scroll, step, drag->forward);
    if (!blocked) {
        spline_show(engine, scroll, milli);
    }
    if (blocked || elapsed >= drag->fling_duration) {
        scroll_fine_settle(engine, blocked ? 0 : scroll, drag->forward);
        return false;
    }
    return true;
}

__attribute__((noinline, minsize)) bool scroll_fine_ios_step(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    drag->travel += (int32_t)drag->speed;
    if (!advance_ios(engine, scroll, drag->travel, false)) {
        return false;
    }
    drag->speed = jui_unsigned_of((uint64_t)drag->speed * ios_keep / per_mille);
    if (drag->speed < ios_stop_speed * per_mille) {
        (void)scroll_fine_show(engine, scroll, drag->travel > 0 ? (uint32_t)drag->travel : 0, drag->forward);
        scroll_fine_settle(engine, scroll, drag->forward);
        return false;
    }
    return true;
}

__attribute__((noinline, minsize)) void scroll_fine_rest(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    if (drag->gliding && scroll->row == 0) {
        uint32_t rem_us = time > drag->motion_clock ? jui_unsigned_of(time - drag->motion_clock) : 0;
        int32_t extra = (int32_t)((drag->speed >> rem_shift) * rem_us / rem_div);
        drag->gliding = advance_ios(engine, scroll, drag->travel + extra, true);
    }
}

__attribute__((noinline, minsize)) void scroll_fine_start(JuiEngine *engine, uint32_t position) {
    JuiDrag *drag = &engine->drag;
    if (drag->bar_hold) {
        bool down = position > drag->start;
        int32_t slop_raw = (int32_t)((uint32_t)jui_scroll_slop * scale_of(engine) / raw_per_css_scale);
        drag->start = down ? drag->start + jui_scroll_slop : drag->start - jui_scroll_slop;
        drag->start_raw = down ? drag->start_raw + slop_raw : drag->start_raw - slop_raw;
        drag->last = drag->start;
        drag->last_raw = drag->start_raw;
    }
    drag->dragging = true;
}

__attribute__((minsize)) static void step_to(JuiEngine *engine, const JuiScroll *scroll, int32_t wanted, uint32_t frac) {
    int32_t limit = (int32_t)jui_scroll_limit(scroll);
    int32_t offset = wanted < 0 ? 0 : (wanted > limit ? limit : wanted);
    anchor_slide(engine, scroll->node, (uint32_t)offset);
    (void)scroll_fine_show(engine, scroll, offset == wanted ? frac : 0, true);
    scroll_pull_past(engine, scroll, wanted - offset);
}

__attribute__((noinline, minsize)) void scroll_fine_follow(JuiEngine *engine, const JuiScroll *scroll, uint32_t position, int32_t raw_pos) {
    JuiDrag *drag = &engine->drag;
    int32_t base = (int32_t)drag->start_offset + jui_signed_part(drag->start_pull);
    if (!scroll_fine_active(engine)) {
        step_to(engine, scroll, base + (int32_t)drag->start - (int32_t)position, 0);
        return;
    }
    int64_t total = drag->start_sub + ((int64_t)drag->start_raw - raw_pos) * fine_unit / scale_of(engine);
    int32_t carry = jui_signed_part(total / per_million);
    int32_t frac = jui_signed_part(total % per_million);
    carry -= frac < 0 ? 1 : 0;
    frac += frac < 0 ? per_million : 0;
    drag->forward = raw_pos != drag->last_raw ? raw_pos < drag->last_raw : drag->forward;
    drag->last_raw = raw_pos;
    drag->last_sub = frac;
    step_to(engine, scroll, base + carry, (uint32_t)frac);
}
