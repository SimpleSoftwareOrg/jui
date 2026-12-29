#include "core/frame/panels.h"
#include "parts.h"

enum {
    halves = 2
};

static uint32_t below(const JuiFrame *frame, const JuiScroll *scroll, uint32_t node) {
    return sdk_top(frame->point[node]) - sdk_top(scroll->rect.point) - scroll->remainder;
}

static uint32_t rank_of(const JuiFrame *frame, const JuiScroll *scroll, uint32_t node) {
    uint32_t height = sdk_height(scroll->rect.size);
    uint32_t top = below(frame, scroll, node);
    if (top < height) {
        return top + 1;
    }
    return top + sdk_height(frame->size[node]) - 1 < top ? height - top : UINT32_MAX;
}

static uint32_t part_in_sight(const JuiEngine *engine, const JuiScroll *scroll) {
    const JuiFrame *frame = &engine->frame;
    uint32_t focused = parts_focused_node(engine);
    uint32_t nearest = UINT32_MAX;
    uint32_t part = scroll->node;
    for (uint32_t node = scroll->node + 1; node < frame->nodes; node++) {
        uint32_t rank = rank_of(frame, scroll, node);
        rank = node == focused && rank < UINT32_MAX ? 0 : rank;
        if (rank < nearest && !jui_frame_hidden(frame, node) && scroll_around(frame, node) == scroll) {
            part = node;
            nearest = rank;
        }
    }
    return part;
}

void turn_keep(JuiEngine *engine, bool anew) {
    const JuiFrame *frame = &engine->frame;
    for (const JuiScroll *scroll = frame->scrolls; scroll < frame->scrolls + frame->scroll_count; scroll++) {
        bool page = scroll->axis == sdk_axis_vertical && !parts_is_list(engine, frame->row[scroll->node]);
        if (page && (!anew || scroll->offset > 0) && (anew || jui_frame_anchor(engine, scroll->node)->key == 0)) {
            uint32_t part = part_in_sight(engine, scroll);
            uint32_t name = jui_component_slot_id(&engine->tables, frame->row[part]) + 1;
            uint32_t offset = jui_frame_scrolled(engine, scroll->node);
            uint32_t top = below(frame, scroll, part) + scroll->offset - offset;
            JuiAnchor anchor = {0, name, frame->item[part], top};
            jui_frame_keep_scroll(engine, scroll->node, offset, &anchor);
        }
    }
}

static uint32_t settled_offset(const JuiFrame *frame, const JuiScroll *scroll, uint32_t node, int64_t down) {
    int64_t place = (int64_t)sdk_top(frame->point[node]) - sdk_top(scroll->rect.point);
    bool outside = scroll->offset > 0 || place + sdk_height(frame->size[node]) > sdk_height(scroll->rect.size);
    return outside ? parts_min(jui_unsigned_part(place - down), jui_scroll_limit(scroll)) : 0;
}

bool turn_settle(JuiEngine *engine, const JuiScroll *scroll) {
    const JuiFrame *frame = &engine->frame;
    JuiAnchor anchor = *jui_frame_anchor(engine, scroll->node);
    if (anchor.key == 0 || anchor.index == sdk_width(scroll->rect.size)) {
        return false;
    }
    anchor.index = sdk_width(scroll->rect.size);
    int64_t height = sdk_height(scroll->rect.size);
    int64_t down = (int32_t)anchor.mean < height ? (int32_t)anchor.mean : height / halves;
    uint32_t offset = scroll->offset;
    JuiPlace kept = {jui_component_row(&engine->tables, anchor.key - 1), anchor.place};
    for (uint32_t node = scroll->node; node < frame->nodes; node++) {
        bool matches = !jui_frame_is_pane(frame, node) && jui_frame_stands(frame, node, kept);
        offset = matches ? settled_offset(frame, scroll, node, down) : offset;
    }
    jui_frame_keep_scroll(engine, scroll->node, scroll->offset, &anchor);
    anchor_shift(engine, scroll->node, (int64_t)offset - scroll->offset);
    return offset != scroll->offset;
}
