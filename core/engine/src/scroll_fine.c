#include "parts.h"

enum {
    per_mille = 1000,
    per_million = 1000000,
    ios_loss = 2,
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

__attribute__((minsize)) static uint32_t scale_of(const JuiEngine *engine) {
    return engine->scale > 0 ? engine->scale : jui_scale_unit;
}

__attribute__((minsize)) static uint32_t clamp_u32(int32_t value, uint32_t limit) {
    return value > 0 ? ((uint32_t)value < limit ? (uint32_t)value : limit) : 0;
}

__attribute__((noinline, minsize)) void scroll_fine_clear(JuiEngine *engine) {
    engine->drag.travel = 0;
    engine->drag.start_sub = 0;
    engine->drag.last_sub = 0;
    engine->scroll_dev = 0;
}

__attribute__((minsize)) uint32_t scroll_fine_sample(const JuiEngine *engine, uint32_t position, int32_t raw) {
    uint32_t scale = scale_of(engine);
    if (scale <= jui_scale_unit) {
        return position;
    }
    return clamp_u32(raw, sample_raw_cap) * (raw_per_css_scale * jui_velocity_sub) / scale;
}

__attribute__((minsize)) int32_t scroll_fine_dev(const JuiEngine *engine, const JuiScroll *scroll) {
    if (scroll == 0 || scroll->row != 0 || jui_frame_scrolled(engine, scroll->node) != engine->scroll_fine_offset || !scroll_fine_active(engine)) {
        return 0;
    }
    return engine->scroll_dev;
}

__attribute__((minsize)) int32_t scroll_fine_sub_of(const JuiEngine *engine, const JuiScroll *scroll) {
    int32_t dev = scroll_fine_dev(engine, scroll);
    return dev == 0 ? 0 : dev * fine_unit / (int32_t)(scale_of(engine) >> fine_shift_bits);
}

__attribute__((minsize)) static bool step_blocked(JuiEngine *engine, const JuiScroll *scroll, uint32_t step, bool forward) {
    return step > 0 && scroll_step(engine, scroll, step, forward ? 0 : scroll_step_back) > 0;
}

__attribute__((minsize)) static bool show_dev(JuiEngine *engine, const JuiScroll *scroll, uint32_t dev, bool forward) {
    uint32_t scrolled = jui_frame_scrolled(engine, scroll->node);
    uint32_t scale = scale_of(engine);
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t room = forward ? (limit > scrolled ? limit - scrolled : 0) : scrolled;
    if (dev == 0 || scale <= jui_scale_unit || scroll->row != 0 || room == 0) {
        engine->scroll_dev = 0;
        return false;
    }
    bool carry = dev * jui_scale_unit >= scale;
    if (carry) {
        (void)step_blocked(engine, scroll, 1, forward);
        scrolled = jui_frame_scrolled(engine, scroll->node);
    }
    engine->scroll_fine_offset = scrolled;
    engine->scroll_dev = carry ? 0 : (forward ? (int32_t)dev : -(int32_t)dev);
    return carry;
}

__attribute__((minsize)) bool scroll_fine_show(JuiEngine *engine, const JuiScroll *scroll, uint32_t mag, bool forward) {
    uint32_t scale = scale_of(engine);
    return show_dev(engine, scroll, ((mag >> fine_shift_bits) * scale + fine_half) / fine_unit, forward);
}

__attribute__((minsize)) void scroll_fine_settle(JuiEngine *engine, const JuiScroll *scroll, bool forward) {
    int32_t dev = scroll_fine_dev(engine, scroll);
    if ((dev > 0 && forward) || (dev < 0 && !forward)) {
        (void)step_blocked(engine, scroll, 1, forward);
    }
    scroll_fine_clear(engine);
}

__attribute__((minsize)) static bool advance_ios(JuiEngine *engine, const JuiScroll *scroll, int32_t pending, bool show) {
    JuiDrag *drag = &engine->drag;
    bool back = pending < 0;
    uint32_t step = back ? 0 : (uint32_t)pending / per_million;
    if (step_blocked(engine, scroll, step, drag->forward)) {
        scroll_fine_clear(engine);
        scroll_bounce(engine, scroll);
        return false;
    }
    drag->travel -= (int32_t)(step * per_million);
    uint32_t mag = back ? (pending > -per_million ? (uint32_t)(-pending) : 0) : (uint32_t)pending - step * per_million;
    if (show && scroll_fine_show(engine, scroll, mag, back ? !drag->forward : drag->forward) && !back) {
        drag->travel -= per_million;
    }
    return true;
}

__attribute__((minsize)) bool scroll_fine_ios_step(JuiEngine *engine, const JuiScroll *scroll) {
    JuiDrag *drag = &engine->drag;
    drag->travel += (int32_t)drag->speed;
    if (!advance_ios(engine, scroll, drag->travel, false)) {
        return false;
    }
    drag->speed -= (drag->speed * ios_loss + per_mille - 1) / per_mille;
    if (drag->speed < ios_stop_speed * per_mille) {
        (void)advance_ios(engine, scroll, drag->travel, true);
        scroll_fine_settle(engine, scroll, drag->forward);
        return false;
    }
    return true;
}

__attribute__((minsize)) void scroll_fine_rest(JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    JuiDrag *drag = &engine->drag;
    if (drag->gliding && scroll->row == 0) {
        uint32_t rem_us = time > drag->motion_clock ? jui_unsigned_of(time - drag->motion_clock) : 0;
        int32_t extra = (int32_t)((drag->speed >> rem_shift) * rem_us / rem_div);
        drag->gliding = advance_ios(engine, scroll, drag->travel + extra, true);
    }
}

__attribute__((minsize)) void scroll_fine_start(JuiEngine *engine, uint32_t position) {
    JuiDrag *drag = &engine->drag;
    if (drag->bar_hold) {
        int32_t step = position > drag->start ? jui_scroll_slop : -jui_scroll_slop;
        drag->start += (uint32_t)step;
        drag->start_raw += step * (int32_t)(scale_of(engine) / raw_per_css_scale);
        drag->last = drag->start;
        drag->last_raw = drag->start_raw;
    }
    drag->dragging = true;
}

__attribute__((minsize)) void scroll_fine_follow(JuiEngine *engine, const JuiScroll *scroll, uint32_t position, int32_t raw_pos) {
    JuiDrag *drag = &engine->drag;
    int32_t base = (int32_t)drag->start_offset + jui_signed_part(drag->start_pull);
    int32_t scale = (int32_t)scale_of(engine);
    int32_t wanted = base + (int32_t)drag->start - (int32_t)position;
    uint32_t dev = 0;
    if (scale > jui_scale_unit) {
        int32_t clamped = (int32_t)clamp_u32(raw_pos, sample_raw_cap);
        int32_t num = (drag->start_sub + drag->start_raw - clamped) * raw_per_css_scale;
        int32_t carry = num / scale;
        int32_t rem = num - carry * scale;
        carry -= rem < 0 ? 1 : 0;
        rem += rem < 0 ? scale : 0;
        drag->forward = clamped != drag->last_raw ? clamped < drag->last_raw : drag->forward;
        drag->last_raw = clamped;
        wanted = base + carry;
        dev = (uint32_t)(rem + jui_scale_unit / halves) / jui_scale_unit;
    }
    uint32_t offset = clamp_u32(wanted, jui_scroll_limit(scroll));
    anchor_slide(engine, scroll->node, offset);
    (void)show_dev(engine, scroll, (int32_t)offset == wanted ? dev : 0, true);
    drag->last_sub = engine->scroll_dev * jui_pointer_unit;
    scroll_pull_past(engine, scroll, wanted - (int32_t)offset);
}
