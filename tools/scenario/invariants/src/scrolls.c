#include "core/host/host.h"
#include "pass.h"

static const JuiScroll *around(const JuiFrame *frame, const JuiScroll *inner) {
    uint32_t node = inner->node;
    const JuiScroll *found = 0;
    for (uint32_t depth = 0; found == 0 && depth < jui_frame_level_cap && pass_node(frame, node); depth++) {
        if (jui_frame_overlay_of(frame, node) < jui_overlay_cap) {
            return 0;
        }
        node = frame->parent[node];
        const JuiScroll *scroll = pass_node(frame, node) ? jui_frame_scroll_of(frame, node) : 0;
        found = scroll != 0 && scroll->axis == inner->axis ? scroll : 0;
    }
    return found;
}

static uint32_t along(const JuiScroll *scroll) {
    return scroll->axis == sdk_axis_horizontal ? sdk_width(scroll->rect.size) : sdk_height(scroll->rect.size);
}

static uint32_t longer_by(const JuiFrame *frame, const JuiScroll *scroll) {
    const JuiScroll *outer = around(frame, scroll);
    uint32_t floor = scroll->axis == sdk_axis_vertical ? jui_host_token(sdk_token_control_height) * jui_weight_floor : 0;
    return outer != 0 && along(scroll) > floor && along(scroll) > along(outer) ? along(scroll) - along(outer) : 0;
}

static JuiRect box_of(const JuiFrame *frame, uint32_t node) {
    const JuiScroll *scroll = jui_frame_scroll_of(frame, node);
    return pass_shown(frame, node, scroll != 0 ? scroll->rect : pass_node_rect(frame, node));
}

static JuiRect in_view(const JuiFrame *frame, uint32_t node) {
    JuiRect seen = box_of(frame, node);
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        uint32_t outer = frame->scrolls[i].node;
        if (pass_encloses(frame, outer, node)) {
            seen = pass_common(seen, box_of(frame, outer));
        }
    }
    return seen;
}

static bool overlap(JuiRect one, JuiRect two) {
    SdkSize both = pass_common(one, two).size;
    return sdk_width(both) > 0 && sdk_height(both) > 0;
}

static bool under_sibling(const JuiFrame *frame, uint32_t node, JuiRect seen) {
    uint32_t parent = frame->parent[node];
    uint32_t end = frame->first[parent] + frame->count[parent];
    for (uint32_t next = node + 1; next < end; next++) {
        bool flowed = !jui_frame_hidden(frame, next) && jui_frame_overlay_of(frame, next) == jui_overlay_cap;
        if (flowed && overlap(seen, in_view(frame, next))) {
            return true;
        }
    }
    return false;
}

static bool under_later(const JuiFrame *frame, uint32_t node) {
    JuiRect seen = in_view(frame, node);
    for (uint32_t depth = 0; depth < jui_frame_level_cap && pass_node(frame, frame->parent[node]); depth++) {
        if (jui_frame_overlay_of(frame, node) < jui_overlay_cap) {
            return false;
        }
        if (under_sibling(frame, node, seen)) {
            return true;
        }
        node = frame->parent[node];
    }
    return false;
}

void rule_scrolls(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        uint32_t longer = longer_by(frame, scroll);
        if (longer > 0 || under_later(frame, scroll->node)) {
            pass_found(pass, "scroll_inside", scroll->node, longer);
        }
    }
}
