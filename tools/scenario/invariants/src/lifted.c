#include "core/frame/panels.h"
#include "core/frame/scroll.h"
#include "pass.h"

enum {
    look_mask = 255
};

static uint32_t first_lifted(const JuiFrame *frame, const JuiOverlay *overlay) {
    return overlay->children != 0 ? frame->first[overlay->node] + overlay->from : overlay->node;
}

static bool panel_draw(const JuiOverlay *overlay, const JuiDraw *draw) {
    return draw->kind == jui_draw_rect && draw->style == overlay->box_style && draw->point == overlay->box.point && draw->size == overlay->box.size;
}

static uint32_t apart(int32_t one, int32_t two) {
    return one > two ? (uint32_t)(one - two) : (uint32_t)(two - one);
}

static void judge_panel(const Pass *pass, const JuiOverlay *overlay) {
    const JuiFrame *frame = pass->frame;
    JuiShift content = jui_frame_content_shift(frame, first_lifted(frame, overlay));
    for (uint32_t i = 0; overlay->boxed != 0 && i < frame->draw_count; i++) {
        if (panel_draw(overlay, &frame->draws[i])) {
            JuiShift panel = jui_frame_content_shift(frame, frame->draws[i].node);
            uint32_t parted = apart(panel.across, content.across) + apart(panel.down, content.down);
            if (parted != 0) {
                pass_found(pass, "overlay_parted", overlay->caller, parted);
            }
        }
    }
}

static JuiRect widened(JuiRect rect, uint32_t gap) {
    uint32_t left = sdk_left(rect.point) > gap ? sdk_left(rect.point) - gap : 0;
    uint32_t top = sdk_top(rect.point) > gap ? sdk_top(rect.point) - gap : 0;
    uint32_t across = sdk_left(rect.point) - left + sdk_width(rect.size) + gap;
    uint32_t down = sdk_top(rect.point) - top + sdk_height(rect.size) + gap;
    return (JuiRect){sdk_point(left, top), sdk_size(across, down)};
}

static void judge_place(const Pass *pass, uint32_t index) {
    const JuiFrame *frame = pass->frame;
    const JuiOverlay *overlay = &frame->overlays[index];
    JuiRect own;
    if (overlay->layer != sdk_overlay_anchored || !jui_frame_overlay_rect(frame, index, &own)) {
        return;
    }
    JuiRect caller = pass_shown(frame, overlay->caller, pass_node_rect(frame, overlay->caller));
    JuiRect seen = pass_shown(frame, first_lifted(frame, overlay), own);
    if (!pass_meets(widened(caller, sdk_token(sdk_token_gap) + 1), seen)) {
        pass_found(pass, "overlay_astray", overlay->caller, sdk_top(seen.point));
    }
}

void rule_lifted(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *overlay = &frame->overlays[i];
        uint32_t look = overlay->box_style & look_mask;
        bool panel = overlay->layer == sdk_overlay_anchored && overlay->boxed != 0;
        if (!pass_node(frame, overlay->caller) || !pass_node(frame, first_lifted(frame, overlay))) {
            continue;
        }
        if (panel && look != sdk_box_popup) {
            pass_found(pass, "overlay_separated", overlay->caller, look);
        }
        judge_panel(pass, overlay);
        judge_place(pass, i);
    }
}
