#include "pass.h"

enum {
    detail_hidden = 1,
    detail_off_viewport = 2,
    detail_off_scroll = 3
};

static bool focus_changed(const Pass *pass) {
    const JuiFocus *focus = &pass->engine->focus;
    return focus->row != pass->checks->focus_row || focus->item != pass->checks->focus_item;
}

static bool inside_scrolls(const JuiFrame *frame, uint32_t node, JuiRect shown) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (pass_moves(frame, scroll, node) && !pass_meets(pass_outer(frame, scroll->node, scroll->rect), shown)) {
            return false;
        }
    }
    return true;
}

static uint32_t reach_detail(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    if (jui_frame_hidden(frame, node)) {
        return detail_hidden;
    }
    JuiRect shown = pass_shown(frame, node, pass_node_rect(frame, node));
    if (!pass_meets(pass_viewport(engine), shown)) {
        return detail_off_viewport;
    }
    return inside_scrolls(frame, node, shown) ? 0 : detail_off_scroll;
}

void rule_reach(const Pass *pass) {
    if (!pass->checks->focus_moved || !focus_changed(pass)) {
        return;
    }
    uint32_t node = pass_focused(pass->engine);
    uint32_t detail = node != jui_row_none ? reach_detail(pass->engine, node) : 0;
    if (detail != 0) {
        pass_found(pass, "focus_visible_after_move", node, detail);
    }
}

static bool focus_drawn(const JuiFrame *frame) {
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool ring = draw->kind == jui_draw_rect && pass_box(draw) == sdk_box_focus_ring;
        if (ring || (pass_variant(draw) & sdk_variant_focused) != 0) {
            return true;
        }
    }
    return false;
}

void rule_focus_shown(const Pass *pass) {
    uint32_t node = pass->engine->focus.keyboard == jui_focus_shown ? pass_focused(pass->engine) : jui_row_none;
    if (node != jui_row_none && reach_detail(pass->engine, node) == 0 && !focus_drawn(pass->frame)) {
        pass_found(pass, "focus_shown", node, 0);
    }
}
