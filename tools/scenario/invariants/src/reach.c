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

static bool encloses(const JuiFrame *frame, uint32_t outer, uint32_t node) {
    uint32_t current = node;
    for (uint32_t depth = 0; depth < jui_frame_level_cap && pass_node(frame, current); depth++) {
        current = frame->parent[current];
        if (current == outer) {
            return true;
        }
    }
    return false;
}

static bool inside_scrolls(const JuiFrame *frame, uint32_t node, JuiRect shown) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (encloses(frame, scroll->node, node) && !pass_meets(scroll->rect, shown)) {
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
        pass_found(pass, invariant_focus_visible, node, detail);
    }
}
