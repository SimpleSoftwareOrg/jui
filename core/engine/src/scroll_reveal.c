#include "parts.h"

const JuiScroll *scroll_around(const JuiFrame *frame, uint32_t node) {
    for (uint32_t depth = 0; node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        const JuiScroll *scroll = jui_frame_scroll_of(frame, node);
        if (scroll != 0) {
            return scroll;
        }
        node = jui_frame_overlay_of(frame, node) < jui_overlay_cap ? jui_row_none : frame->parent[node];
    }
    return 0;
}

const JuiScroll *scroll_outside(const JuiFrame *frame, const JuiScroll *scroll) {
    bool lifted = jui_frame_overlay_of(frame, scroll->node) < jui_overlay_cap;
    return lifted ? 0 : scroll_around(frame, frame->parent[scroll->node]);
}

static int64_t moved_since(const JuiEngine *engine, const JuiScroll *scroll) {
    return scroll->row > 0 ? 0 : (int64_t)jui_frame_scrolled(engine, scroll->node) - scroll->offset;
}

int64_t scroll_view_start(const JuiEngine *engine, const JuiScroll *scroll) {
    return scroll_along(scroll->rect.point, scroll->axis) + scroll->remainder + moved_since(engine, scroll);
}

static uint32_t nearer(int64_t first, int64_t second) {
    return parts_min(jui_unsigned_part(first), jui_unsigned_part(second));
}

static void reveal_kept(JuiEngine *engine, const JuiScroll *scroll, JuiRect rect, bool keep) {
    int64_t top = scroll_along(rect.point, scroll->axis);
    int64_t bottom = top + scroll_along(rect.size, scroll->axis);
    int64_t view_top = scroll_view_start(engine, scroll);
    int64_t view_bottom = view_top + scroll_along(scroll->rect.size, scroll->axis);
    bool back = top < view_top && bottom < view_bottom;
    if (!back && !(top > view_top && bottom > view_bottom)) {
        return;
    }
    uint32_t delta = back ? nearer(view_top - top, view_bottom - bottom) : nearer(bottom - view_bottom, top - view_top);
    uint32_t flags = (back ? scroll_step_back : 0) | (keep ? scroll_step_keep : 0);
    engine->drag.gliding = false;
    (void)scroll_step(engine, scroll, delta, flags);
}

static uint32_t seen_place(uint32_t place, const JuiScroll *scroll, uint32_t offset) {
    int64_t seen = (int64_t)place - scroll->remainder - offset + scroll->offset;
    return parts_min(jui_unsigned_part(seen), sdk_pack_mask);
}

static JuiRect seen_from(const JuiScroll *scroll, JuiRect rect, uint32_t offset) {
    uint32_t left = sdk_left(rect.point);
    uint32_t top = sdk_top(rect.point);
    bool across = scroll->axis == sdk_axis_horizontal;
    rect.point = sdk_point(across ? seen_place(left, scroll, offset) : left, across ? top : seen_place(top, scroll, offset));
    return rect;
}

static bool held_apart(const JuiEngine *engine, const JuiScroll *scroll, uint32_t node, uint32_t *item) {
    uint32_t held = parts_is_list(engine, engine->frame.row[scroll->node]) ? parts_list_held(engine, scroll->node) : jui_row_none;
    if (held == jui_row_none || !jui_frame_within(&engine->frame, node, held)) {
        return false;
    }
    PartsBuilt built;
    parts_built(engine, scroll->node, scroll->axis, &built);
    *item = parts_list_position(engine, held);
    return *item + 1 < built.index || *item > built.last_index + 1;
}

static bool jump_held(JuiEngine *engine, const JuiScroll *scroll, uint32_t node, bool outer_box) {
    uint32_t item = 0;
    if (!held_apart(engine, scroll, node, &item)) {
        return false;
    }
    engine->drag.gliding = false;
    (void)anchor_go(engine, scroll->node, item);
    if (outer_box && engine->focus.tab_pending == 0 && node == parts_focused_node(engine)) {
        engine->focus.tab_pending = jui_tab_reveal;
    }
    return true;
}

static bool reveal_up(JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t mode) {
    const JuiFrame *frame = &engine->frame;
    const JuiScroll *scroll = scroll_around(frame, node);
    bool moved = false;
    bool outer_box = mode == jui_reveal_none;
    if (outer_box) {
        engine->drag.gliding = false;
    }
    for (uint32_t depth = 0; scroll != 0 && depth < jui_frame_level_cap; depth++) {
        bool jumped = jump_held(engine, scroll, node, outer_box);
        if (!jumped) {
            reveal_kept(engine, scroll, rect, mode == jui_reveal_turn);
        }
        uint32_t offset = jui_frame_scrolled(engine, scroll->node);
        moved = moved || jumped || offset != scroll->offset;
        rect = outer_box ? scroll->rect : seen_from(scroll, rect, offset);
        scroll = scroll_outside(frame, scroll);
    }
    return moved;
}

void scroll_reveal(JuiEngine *engine, uint32_t index) {
    const JuiTarget *target = &engine->frame.targets[index];
    scroll_reveal_rect(engine, target->node, target->rect);
}

bool scroll_reveal_focused(JuiEngine *engine) {
    uint32_t index = parts_focused_target(engine);
    if (index == jui_row_none) {
        return false;
    }
    const JuiTarget *target = &engine->frame.targets[index];
    return reveal_up(engine, target->node, target->rect, jui_reveal_none);
}

void scroll_reveal_rect_raw(JuiEngine *engine, uint32_t node, SdkPoint point, SdkSize size) {
    (void)reveal_up(engine, node, (JuiRect){point, size}, jui_reveal_none);
}

static bool spans_meet(int64_t start, int64_t extent, int64_t other_start, int64_t other_extent) {
    return start < other_start + other_extent && other_start < start + extent;
}

static bool seen_rects_meet(JuiRect first, JuiShift moved, JuiRect second, JuiShift other) {
    int64_t left = (int64_t)sdk_left(first.point) - moved.across;
    int64_t top = (int64_t)sdk_top(first.point) - moved.down;
    int64_t other_left = (int64_t)sdk_left(second.point) - other.across;
    int64_t other_top = (int64_t)sdk_top(second.point) - other.down;
    bool across = spans_meet(left, sdk_width(first.size), other_left, sdk_width(second.size));
    return across && spans_meet(top, sdk_height(first.size), other_top, sdk_height(second.size));
}

bool scroll_target_shown(const JuiEngine *engine, uint32_t index) {
    const JuiFrame *frame = &engine->frame;
    const JuiTarget *target = &frame->targets[index];
    JuiShift moved = jui_frame_content_shift(frame, target->node);
    JuiShift still = {0, 0};
    JuiRect screen = {sdk_point(0, 0), engine->viewport};
    bool shown = seen_rects_meet(target->rect, moved, screen, still);
    uint32_t node = target->node;
    for (uint32_t depth = 0; shown && node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        node = frame->parent[node];
        const JuiScroll *scroll = node < frame->nodes ? jui_frame_scroll_of(frame, node) : 0;
        shown = scroll == 0 || seen_rects_meet(target->rect, moved, scroll->rect, jui_frame_outer_shift(frame, node));
    }
    return shown;
}

static JuiRect item_around(const JuiFrame *frame, uint32_t node) {
    uint32_t item = node;
    for (uint32_t i = 0; i < frame->marks.name_count; i++) {
        item = frame->marks.names[i].node == node ? frame->marks.names[i].hint_source : item;
    }
    return (JuiRect){frame->point[item], frame->size[item]};
}

bool scroll_reveal_caret(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t reveal = engine->focus.caret_reveal;
    bool field = reveal == jui_reveal_field;
    bool editing = reveal != jui_reveal_none && jui_frame_editor_at(engine, frame->editor_node);
    JuiRect rect = editing && field ? item_around(frame, frame->editor_node) : frame->caret_rect;
    bool due = editing && sdk_height(rect.size) > 0;
    engine->focus.caret_reveal = field ? jui_reveal_caret : jui_reveal_none;
    return due && reveal_up(engine, frame->editor_node, rect, reveal);
}
