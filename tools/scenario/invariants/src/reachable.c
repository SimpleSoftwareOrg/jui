#include "pass.h"

enum {
    detail_partly = 1,
    detail_wholly = 2
};

static bool scrolled(const JuiFrame *frame, uint32_t node, uint32_t axis) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        if (frame->scrolls[i].axis == axis && pass_encloses(frame, frame->scrolls[i].node, node)) {
            return true;
        }
    }
    return false;
}

static bool brought_in(const JuiFrame *frame, uint32_t node, JuiRect viewport, JuiRect shown) {
    bool wide = sdk_left(shown.point) + sdk_width(shown.size) > sdk_width(viewport.size);
    bool high = sdk_top(shown.point) + sdk_height(shown.size) > sdk_height(viewport.size);
    return (!wide || scrolled(frame, node, sdk_axis_horizontal)) && (!high || scrolled(frame, node, sdk_axis_vertical));
}

static uint32_t reach_of(const Pass *pass, const JuiTarget *target) {
    const JuiFrame *frame = pass->frame;
    if (!pass_node(frame, target->node) || jui_frame_hidden(frame, target->node) || sdk_width(target->rect.size) == 0) {
        return 0;
    }
    JuiRect viewport = pass_viewport(pass->engine);
    JuiRect shown = pass_shown(frame, target->node, target->rect);
    if (brought_in(frame, target->node, viewport, shown)) {
        return 0;
    }
    return pass_meets(viewport, shown) ? detail_partly : detail_wholly;
}

void rule_reachable(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    if ((pass->checks->options & invariant_reach) == 0) {
        return;
    }
    for (uint32_t i = 0; i < frame->target_count; i++) {
        uint32_t detail = reach_of(pass, &frame->targets[i]);
        if (detail != 0) {
            pass_found(pass, "target_reachable", frame->targets[i].node, detail);
        }
    }
}
