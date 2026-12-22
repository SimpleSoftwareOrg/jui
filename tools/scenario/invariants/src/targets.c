#include "pass.h"

enum {
    floor_everywhere = 24,
    floor_phone = 44,
    halves = 2
};

static bool inside_scrolls(const JuiFrame *frame, uint32_t node, JuiRect shown) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (pass_encloses(frame, scroll->node, node) && !pass_holds(pass_shown(frame, scroll->node, scroll->rect), shown)) {
            return false;
        }
    }
    return true;
}

bool pass_whole(const Pass *pass, const JuiTarget *target, JuiRect *shown) {
    const JuiFrame *frame = pass->frame;
    if (!pass_node(frame, target->node) || jui_frame_hidden(frame, target->node) || sdk_width(target->rect.size) == 0) {
        return false;
    }
    *shown = pass_shown(frame, target->node, target->rect);
    bool cut = shown->size != target->rect.size;
    return !cut && pass_holds(pass_viewport(pass->engine), *shown) && inside_scrolls(frame, target->node, *shown);
}

static uint32_t short_side(JuiRect rect) {
    return sdk_width(rect.size) < sdk_height(rect.size) ? sdk_width(rect.size) : sdk_height(rect.size);
}

static uint64_t gap(uint32_t point, uint32_t low, uint32_t high) {
    uint32_t outside = point < low ? low - point : (point > high ? point - high : 0);
    return (uint64_t)outside * outside;
}

static uint64_t distance_to(JuiRect rect, uint32_t across, uint32_t down) {
    uint32_t left = sdk_left(rect.point);
    uint32_t top = sdk_top(rect.point);
    return gap(across, left, left + sdk_width(rect.size)) + gap(down, top, top + sdk_height(rect.size));
}

static uint64_t centres_apart(JuiRect one, JuiRect two) {
    uint32_t across = sdk_left(two.point) + sdk_width(two.size) / halves;
    uint32_t down = sdk_top(two.point) + sdk_height(two.size) / halves;
    JuiRect centre = {sdk_point(sdk_left(one.point) + sdk_width(one.size) / halves, sdk_top(one.point) + sdk_height(one.size) / halves), 0};
    return distance_to(centre, across, down);
}

static bool crowds(JuiRect small, JuiRect other) {
    uint64_t radius = floor_everywhere / halves;
    if (pass_holds(other, small) || pass_holds(small, other)) {
        return false;
    }
    uint32_t across = sdk_left(small.point) + sdk_width(small.size) / halves;
    uint32_t down = sdk_top(small.point) + sdk_height(small.size) / halves;
    bool near = distance_to(other, across, down) < radius * radius;
    uint64_t span = floor_everywhere;
    return near || (short_side(other) < floor_everywhere && centres_apart(small, other) < span * span);
}

static bool spaced(const Pass *pass, uint32_t index, JuiRect small) {
    const JuiFrame *frame = pass->frame;
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = floor; i < frame->target_count; i++) {
        JuiRect other;
        if (i != index && pass_whole(pass, &frame->targets[i], &other) && crowds(small, other)) {
            return false;
        }
    }
    return true;
}

void rule_targets(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    bool phone = (pass->checks->options & invariant_phone) != 0;
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = floor; i < frame->target_count; i++) {
        JuiRect shown;
        if (!pass_whole(pass, &frame->targets[i], &shown)) {
            continue;
        }
        uint32_t side = short_side(shown);
        bool small = phone ? side < floor_phone : side < floor_everywhere && !spaced(pass, i, shown);
        if (small) {
            pass_found(pass, "target_size", frame->targets[i].node, side);
        }
    }
}
