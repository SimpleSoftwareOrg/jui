#include "core/frame/panels.h"
#include "parts.h"

enum {
    halves = 2
};

void turn_keep(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (const JuiScroll *scroll = frame->scrolls; scroll < frame->scrolls + frame->scroll_count; scroll++) {
        bool page = scroll->axis == sdk_axis_vertical && !parts_is_list(engine, frame->row[scroll->node]);
        const JuiHold *hold = page && jui_frame_anchor(engine, scroll->node)->key == 0 ? hold_turn(engine, scroll) : 0;
        if (hold != 0) {
            JuiAnchor anchor = {0, jui_component_slot_id(&engine->tables, frame->row[hold->node]) + 1, frame->item[hold->node], (uint32_t)hold->place[0]};
            jui_frame_keep_scroll(engine, scroll->node, jui_frame_scrolled(engine, scroll->node), &anchor);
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
