#include "pass.h"

#include "core/frame/panels.h"

static uint32_t past(uint32_t start, uint32_t length, uint32_t room) {
    return start + length > room ? start + length - room : 0;
}

static uint32_t overflow(const JuiEngine *engine, JuiRect rect) {
    uint32_t across = past(sdk_left(rect.point), sdk_width(rect.size), sdk_width(engine->viewport));
    uint32_t down = past(sdk_top(rect.point), sdk_height(rect.size), sdk_height(engine->viewport));
    return across > down ? across : down;
}

static bool uncut(const JuiFrame *frame, uint32_t overlay) {
    bool anchored = overlay < frame->overlay_count && frame->overlays[overlay].layer == sdk_overlay_anchored;
    return anchored && !jui_frame_is_pane(frame, frame->overlays[overlay].node);
}

static void judge(const Pass *pass, uint32_t node, JuiRect rect) {
    uint32_t outside = overflow(pass->engine, rect);
    if (outside != 0) {
        pass_found(pass, "overlay_inside", node, outside);
    }
}

static void judge_rings(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool ring = draw->kind == jui_draw_rect && pass_box(draw) == sdk_box_focus_ring;
        if (ring && pass_node(frame, draw->node) && uncut(frame, jui_frame_owner(frame, draw->node))) {
            judge(pass, draw->node, (JuiRect){draw->point, draw->size});
        }
    }
}

static void judge_modal(const Pass *pass, const JuiOverlay *lifted) {
    bool shown = pass_node(pass->frame, lifted->node) && !jui_frame_hidden(pass->frame, lifted->node);
    SdkSize window = pass->engine->viewport;
    bool whole = lifted->boxed == 0 || (sdk_width(lifted->box.size) >= sdk_width(window) && sdk_height(lifted->box.size) >= sdk_height(window));
    if (lifted->layer == sdk_overlay_modal && shown && whole) {
        pass_found(pass, "modal_way_out", lifted->caller, 0);
    }
}

void rule_overlay(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *lifted = &frame->overlays[i];
        judge_modal(pass, lifted);
        if (lifted->layer == sdk_overlay_anchored && lifted->boxed != 0) {
            judge(pass, lifted->caller, lifted->box);
        } else if (lifted->layer == sdk_overlay_anchored && lifted->placed != 0) {
            judge(pass, lifted->node, pass_node_rect(frame, lifted->node));
        }
    }
    judge_rings(pass);
}
