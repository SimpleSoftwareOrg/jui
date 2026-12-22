#include "pass.h"

static uint32_t past(uint32_t start, uint32_t length, uint32_t room) {
    return start + length > room ? start + length - room : 0;
}

static uint32_t overflow(const JuiEngine *engine, JuiRect rect) {
    uint32_t across = past(sdk_left(rect.point), sdk_width(rect.size), sdk_width(engine->viewport));
    uint32_t down = past(sdk_top(rect.point), sdk_height(rect.size), sdk_height(engine->viewport));
    return across > down ? across : down;
}

static bool anchored(const JuiFrame *frame, uint32_t overlay) {
    return overlay < frame->overlay_count && frame->overlays[overlay].layer == sdk_overlay_anchored;
}

static void judge(const Pass *pass, uint32_t node, JuiRect rect) {
    uint32_t outside = overflow(pass->engine, rect);
    if (outside != 0) {
        pass_found(pass, invariant_overlay_inside, node, outside);
    }
}

static void judge_rings(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool ring = draw->kind == jui_draw_rect && pass_box(draw) == sdk_box_focus_ring;
        if (ring && pass_node(frame, draw->node) && anchored(frame, jui_frame_owner(frame, draw->node))) {
            judge(pass, draw->node, (JuiRect){draw->point, draw->size});
        }
    }
}

void rule_overlay(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *lifted = &frame->overlays[i];
        if (lifted->layer == sdk_overlay_anchored && lifted->boxed != 0) {
            judge(pass, lifted->caller, lifted->box);
        } else if (lifted->layer == sdk_overlay_anchored && lifted->placed != 0 && lifted->children == 0) {
            judge(pass, lifted->node, pass_node_rect(frame, lifted->node));
        }
    }
    judge_rings(pass);
}
