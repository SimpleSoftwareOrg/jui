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
    return pass_outer(frame, node, scroll != 0 ? scroll->rect : pass_node_rect(frame, node));
}

JuiRect pass_seen(const JuiFrame *frame, uint32_t node, JuiRect shown) {
    JuiRect seen = shown;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        uint32_t outer = frame->scrolls[i].node;
        if (pass_moves(frame, &frame->scrolls[i], node) && jui_frame_owner(frame, outer) == jui_frame_owner(frame, node)) {
            seen = pass_common(seen, box_of(frame, outer));
        }
    }
    return seen;
}

static JuiRect in_view(const JuiFrame *frame, uint32_t node) {
    return pass_seen(frame, node, box_of(frame, node));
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

static uint32_t end_of(uint32_t start, uint32_t length) {
    return start + length;
}

static uint32_t more(uint32_t one, uint32_t two) {
    return one > two ? one - two : 0;
}

static uint32_t outside(JuiRect view, JuiRect seen) {
    uint32_t left = more(sdk_left(view.point), sdk_left(seen.point));
    uint32_t top = more(sdk_top(view.point), sdk_top(seen.point));
    uint32_t right = more(end_of(sdk_left(seen.point), sdk_width(seen.size)), end_of(sdk_left(view.point), sdk_width(view.size)));
    uint32_t bottom = more(end_of(sdk_top(seen.point), sdk_height(seen.size)), end_of(sdk_top(view.point), sdk_height(view.size)));
    uint32_t across = left > right ? left : right;
    uint32_t down = top > bottom ? top : bottom;
    return across > down ? across : down;
}

uint32_t invariants_bar(Invariants *checks, JuiEngine *engine, JuiRect whole, JuiRect seen) {
    const JuiFrame *frame = &engine->frame;
    Pass pass = {checks, engine, frame};
    uint32_t owner = jui_row_none;
    uint32_t over = 0;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (pass_holds(pass_outer(frame, scroll->node, scroll->rect), whole)) {
            uint32_t past = outside(in_view(frame, scroll->node), seen);
            over = owner == jui_row_none || past < over ? past : over;
            owner = scroll->node;
        }
    }
    if (over > 0) {
        pass_found(&pass, "bar_in_view", owner, over);
    }
    return checks->found_count;
}
