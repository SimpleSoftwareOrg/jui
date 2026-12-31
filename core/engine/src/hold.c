#include "parts.h"

enum {
    rank_finger = 0,
    rank_focused = 1,
    rank_begins = 2,
    rank_cut = 1 << 24,
    rank_far = 1 << 26,
    rank_none = 1 << 27,
    place_none = INT32_MIN
};

typedef struct {
    const JuiScroll *scroll[jui_hold_levels];
} Around;

static SdkPoint finger_at(const JuiDrag *drag) {
    if (!drag->dragging) {
        return drag->mouse;
    }
    return drag->axis == sdk_axis_horizontal ? sdk_point(drag->last, sdk_top(drag->mouse)) : sdk_point(sdk_left(drag->mouse), drag->last);
}

static Around around_of(const JuiFrame *frame, uint32_t node) {
    const JuiScroll *scroll = scroll_around(frame, node);
    scroll = scroll != 0 && scroll->node == node ? scroll_outside(frame, scroll) : scroll;
    return (Around){{scroll, scroll != 0 ? scroll_outside(frame, scroll) : 0}};
}

static int64_t place_in(const JuiEngine *engine, const Around *around, uint32_t level, uint32_t node) {
    const JuiScroll *scroll = around->scroll[level];
    const JuiScroll *inner = around->scroll[0];
    int64_t place = scroll_along(engine->frame.point[node], scroll->axis) - scroll_view_start(engine, scroll) - scroll->over;
    bool shifted = level > 0 && inner->axis == scroll->axis;
    return shifted ? place + scroll_along(inner->rect.point, inner->axis) - scroll_view_start(engine, inner) - inner->over : place;
}

static uint32_t lines_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        if (frame->a11y_rows.rows[i].node == node) {
            return frame->size[node];
        }
    }
    return 0;
}

static bool scrolled(const JuiEngine *engine, const JuiScroll *scroll) {
    return jui_frame_scrolled(engine, scroll->node) > 0;
}

static bool left_start(const JuiEngine *engine, const Around *around, const int64_t *place) {
    const JuiScroll *scroll = around->scroll[0];
    const JuiScroll *outer = around->scroll[1];
    return scrolled(engine, scroll) || (outer != 0 && outer->axis == scroll->axis && scrolled(engine, outer) && place[1] < place[0]);
}

static uint32_t rank_of(int64_t top, int64_t drawn) {
    return top < 0 ? rank_cut + parts_min(jui_unsigned_part(-top), rank_cut - 1) : rank_begins + jui_unsigned_part(drawn);
}

static uint32_t seen(const JuiEngine *engine, const Around *around, uint32_t node, int64_t *place) {
    uint32_t rank = rank_none;
    int64_t top = INT64_MAX;
    for (uint32_t level = 0; level < jui_hold_levels && around->scroll[level] != 0; level++) {
        const JuiScroll *scroll = around->scroll[level];
        uint32_t view = scroll_along(scroll->rect.size, scroll->axis);
        place[level] = place_in(engine, around, level, node);
        if (place[level] >= view || (place[level] < 0 && place[level] + scroll_along(engine->frame.size[node], scroll->axis) <= 0)) {
            return rank_none;
        }
        top = place[level] < top ? place[level] : top;
        rank = rank_of(top, place[level]);
    }
    return rank;
}

static JuiPlace part_of(const JuiFrame *frame, uint32_t node) {
    JuiPlace part = jui_frame_place(frame, node);
    return jui_frame_find(frame, part.row, part.item) == node ? part : parts_nowhere;
}

static int32_t place_kept(bool kept, int64_t place) {
    return kept ? jui_signed_part(place) : place_none;
}

static void keep_part(JuiEngine *engine, uint32_t node, uint32_t rank, bool all) {
    const JuiFrame *frame = &engine->frame;
    JuiHolds *holds = &engine->holds;
    Around around = around_of(frame, node);
    int64_t place[jui_hold_levels] = {0, 0};
    uint32_t own = holds->count == jui_hold_cap || jui_frame_hidden(frame, node) ? rank_none : seen(engine, &around, node, place);
    if (own == rank_none) {
        return;
    }
    uint32_t area = around.scroll[0]->node;
    bool outer = around.scroll[1] != 0 && (all || scrolled(engine, around.scroll[1]));
    JuiHold *hold = &holds->parts[holds->count++];
    *hold = (JuiHold){part_of(frame, node), node, frame->row[area], 0, rank < rank_begins ? rank : own, {
        place_kept(all || left_start(engine, &around, place), place[0]), place_kept(outer, place[1])
    }};
    hold->key = frame->parent[node] == area ? parts_item_key(engine, node) : 0;
}

static void keep_children(JuiEngine *engine, uint32_t node, bool all) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        if (jui_frame_overlay_of(frame, child) == jui_overlay_cap) {
            keep_part(engine, child, rank_begins, all);
        }
    }
}

static void keep_scroll(JuiEngine *engine, const JuiScroll *scroll, bool all) {
    const JuiHolds *holds = &engine->holds;
    uint32_t first = holds->count;
    keep_children(engine, scroll->node, all);
    for (uint32_t i = first; i < holds->count; i++) {
        if (holds->parts[i].rank >= rank_cut) {
            keep_children(engine, holds->parts[i].node, all);
        }
    }
}

static void keep_all(JuiEngine *engine, bool turns, bool all) {
    const JuiFrame *frame = &engine->frame;
    engine->holds.count = 0;
    engine->holds.lines = 0;
    if (engine->drag.held) {
        uint32_t node = parts_node_at(frame, finger_at(&engine->drag));
        engine->holds.lines = lines_of(frame, node);
        keep_part(engine, node, rank_finger, true);
    }
    keep_part(engine, parts_focused_node(engine), rank_focused, all);
    for (uint32_t i = 0; i < frame->scroll_count && (all || !turns); i++) {
        bool own = engine->holds.lines != 0 && parts_is_list(engine, frame->row[frame->scrolls[i].node]);
        if (all || (!own && scrolled(engine, &frame->scrolls[i]))) {
            keep_scroll(engine, &frame->scrolls[i], all);
        }
    }
}

const JuiHold *hold_turn(JuiEngine *engine, const JuiScroll *scroll) {
    const JuiHold *best = 0;
    keep_all(engine, true, true);
    for (const JuiHold *hold = engine->holds.parts; hold < engine->holds.parts + engine->holds.count; hold++) {
        bool better = hold->rank != rank_finger && (best == 0 || hold->rank < best->rank);
        best = better && around_of(&engine->frame, hold->node).scroll[0] == scroll ? hold : best;
    }
    return best;
}

void hold_keep(JuiEngine *engine, bool due) {
    engine->holds.count = 0;
    if (due) {
        keep_all(engine, sdk_width(engine->frame.max[0]) != sdk_width(engine->viewport), false);
    }
}

typedef struct {
    int64_t way;
    uint32_t rank;
} Way;

static bool grown(const JuiEngine *engine, const JuiHold *hold, uint32_t node) {
    return hold->rank == rank_finger && engine->holds.lines != 0 && engine->holds.lines != engine->frame.size[node];
}

static bool stands(const JuiEngine *engine, const JuiHold *hold, const Around *around, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    return frame->row[around->scroll[0]->node] == hold->area && !grown(engine, hold, node) && !jui_frame_hidden(frame, node);
}

static Way way_of(const JuiEngine *engine, const JuiHold *hold, const JuiScroll *scroll) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = hold->part.row != jui_row_none ? jui_frame_find(frame, hold->part.row, hold->part.item) : jui_row_none;
    Around around = around_of(frame, node);
    uint32_t level = around.scroll[0] == scroll ? 0 : 1;
    if (around.scroll[level] != scroll || hold->place[level] == place_none || !stands(engine, hold, &around, node)) {
        return (Way){0, rank_none};
    }
    int64_t way = place_in(engine, &around, level, node) - hold->place[level];
    int64_t window = scroll_along(scroll->rect.size, scroll->axis);
    if (way < window && way > -window) {
        return (Way){way, hold->rank};
    }
    return (Way){way, engine->drag.held ? rank_none : hold->rank + rank_far};
}

static bool settle(JuiEngine *engine, const JuiScroll *scroll) {
    const JuiHolds *holds = &engine->holds;
    Way best = {0, rank_none};
    for (uint32_t i = 0; i < holds->count; i++) {
        Way way = holds->parts[i].rank < best.rank ? way_of(engine, &holds->parts[i], scroll) : best;
        best = way.rank < best.rank ? way : best;
    }
    uint32_t offset = jui_frame_scrolled(engine, scroll->node);
    uint32_t wanted = parts_min(jui_unsigned_part(offset + best.way), jui_scroll_limit(scroll));
    if (best.rank == rank_none) {
        return false;
    }
    anchor_shift(engine, scroll->node, (int64_t)wanted - offset);
    return wanted != offset;
}

bool hold_settle(JuiEngine *engine) {
    bool again = false;
    for (uint32_t i = engine->holds.count > 0 ? engine->frame.scroll_count : 0; i > 0; i--) {
        again = settle(engine, &engine->frame.scrolls[i - 1]) || again;
    }
    return again;
}
