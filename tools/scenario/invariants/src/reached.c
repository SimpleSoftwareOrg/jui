#include "core/frame/panels.h"
#include "pass.h"

enum {
    halves = 2,
    layer_page = 0
};

static SdkPoint centre_of(JuiRect rect) {
    return sdk_point(sdk_left(rect.point) + sdk_width(rect.size) / halves, sdk_top(rect.point) + sdk_height(rect.size) / halves);
}

static uint32_t layer_of(const JuiFrame *frame, uint32_t overlay) {
    return overlay < frame->overlay_count ? frame->overlays[overlay].layer : layer_page;
}

static uint32_t panel_over(const JuiFrame *frame, SdkPoint point) {
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        JuiRect rect;
        JuiRect dot = {point, sdk_size(1, 1)};
        if (frame->overlays[i].layer == sdk_overlay_anchored && jui_frame_overlay_rect(frame, i, &rect) && pass_holds(rect, dot)) {
            return i;
        }
    }
    return jui_overlay_cap;
}

static bool may_cover(const JuiFrame *frame, uint32_t over, uint32_t under) {
    uint32_t below = layer_of(frame, under);
    bool notice = layer_of(frame, over) == sdk_overlay_toast && (below == layer_page || below == sdk_overlay_toast);
    return over != under && (notice || layer_of(frame, over) == sdk_overlay_anchored);
}

static bool lost(const Pass *pass, uint32_t index, SdkPoint centre, uint32_t hit) {
    const JuiFrame *frame = pass->frame;
    uint32_t node = frame->targets[index].node;
    uint32_t struck = hit != jui_row_none ? frame->targets[hit].node : jui_row_none;
    uint32_t over = hit != jui_row_none ? jui_frame_owner(frame, struck) : panel_over(frame, centre);
    return struck != node && !pass_encloses(frame, node, struck) && !may_cover(frame, over, jui_frame_owner(frame, node));
}

void rule_reached(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = floor; i < frame->target_count; i++) {
        JuiRect shown;
        if (!pass_whole(pass, &frame->targets[i], &shown)) {
            continue;
        }
        uint32_t hit = jui_engine_target_at(pass->engine, centre_of(shown));
        if (lost(pass, i, centre_of(shown), hit)) {
            uint32_t slot = hit != jui_row_none ? jui_component_slot_id(&pass->engine->tables, frame->targets[hit].row) : 0;
            pass_found(pass, "target_reached", frame->targets[i].node, slot);
        }
    }
}
