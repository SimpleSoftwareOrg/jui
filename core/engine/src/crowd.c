#include "parts.h"

#include "core/components/basic/basic.h"

enum {
    crowd_steps = jui_list_window,
    crowd_end = crowd_steps * 2,
    spare_items = 2,
    halves = 2
};

static uint32_t needed(const JuiEngine *engine, uint32_t extent) {
    return extent > 0 ? (sdk_width(engine->viewport) + sdk_height(engine->viewport)) / extent + spare_items : 1;
}

static bool in_an_item(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t child = node;
    for (uint32_t above = frame->parent[node]; above != jui_row_none; above = frame->parent[above]) {
        if (frame->index[child] != jui_row_none && parts_is_list(engine, frame->row[above])) {
            return true;
        }
        child = above;
    }
    return false;
}

static uint32_t part_left(uint32_t crowd, uint32_t wanted) {
    return crowd < crowd_steps ? wanted * (crowd_steps - crowd) / crowd_steps : 0;
}

uint32_t crowd_items(const JuiEngine *engine, uint32_t node, uint32_t wanted) {
    uint32_t crowd = engine->frame.crowd;
    if (page_basic_kind(engine, node) == jui_basic_kind_count) {
        uint32_t left = part_left(crowd, wanted);
        return parts_min(wanted, left > jui_list_window ? left : jui_list_window);
    }
    if (crowd == 0 || !parts_is_list(engine, engine->frame.row[node]) || in_an_item(engine, node)) {
        return wanted;
    }
    uint32_t least = parts_min(needed(engine, sdk_left(jui_frame_anchor(engine, node)->mean)), wanted);
    if (crowd >= crowd_steps) {
        return parts_min(least, crowd_end - crowd);
    }
    uint32_t part = part_left(crowd, wanted);
    return part > least ? part : least;
}

static bool fits(JuiEngine *engine, uint32_t crowd) {
    engine->frame.crowd = crowd;
    return build_nodes(engine, true);
}

static uint32_t least_crowd(JuiEngine *engine, uint32_t last) {
    uint32_t low = 0;
    uint32_t high = crowd_end;
    uint32_t step = last > 0 ? 0 : crowd_end;
    uint32_t probe = last > 0 ? last - 1 : 0;
    while (low < high) {
        bool enough = fits(engine, probe);
        low = enough ? low : probe + 1;
        high = enough ? probe : high;
        probe = parts_min(low + step, (low + high) / halves);
        step = step * halves + 1;
    }
    return low;
}

void build_frame(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    frame->ahead = frame->crowd == 0 && (frame->ahead || frame->nodes <= jui_frame_node_cap / halves);
    if (frame->ahead && fits(engine, 0)) {
        return;
    }
    frame->ahead = false;
    uint32_t crowd = least_crowd(engine, engine->frame.crowd);
    if (crowd == crowd_end) {
        engine->frame.crowd = 0;
        (void)build_nodes(engine, false);
        return;
    }
    if (engine->frame.crowd != crowd) {
        (void)fits(engine, crowd);
    }
}

static uint32_t end_along(JuiRect rect, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_left(rect.point) + sdk_width(rect.size) : sdk_top(rect.point) + sdk_height(rect.size);
}

static bool more_follow(const JuiEngine *engine, uint32_t node, uint32_t last) {
    uint32_t index = engine->frame.index[last];
    return index != jui_row_none && index + 1 < parts_list_count(engine, node);
}

static bool ends_in_view(const JuiEngine *engine, const JuiScroll *scroll) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = scroll->node;
    if (frame->count[node] == 0) {
        return false;
    }
    uint32_t last = frame->first[node] + frame->count[node] - 1;
    last -= last == parts_list_held(engine, node) ? 1 : 0;
    JuiRect rect = {frame->point[last], frame->size[last]};
    return more_follow(engine, node, last) && end_along(rect, scroll->axis) <= end_along(scroll->rect, scroll->axis) + scroll->remainder;
}

uint32_t crowd_short(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->scroll_count && frame->crowd > 0; i++) {
        if (ends_in_view(engine, &frame->scrolls[i])) {
            return frame->scrolls[i].node;
        }
    }
    return jui_row_none;
}
