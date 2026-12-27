#include "core/frame/panels.h"
#include "item_keys.h"

enum {
    halves = 2,
    back_factor = 2,
    place_known = 0,
    place_guessed = 1,
    place_at_end = 2
};

typedef struct {
    uint32_t place;
    uint32_t items;
} Scale;

typedef struct {
    uint32_t offset;
    uint32_t limit;
} Reach;

static bool lifted(const JuiEngine *engine, uint32_t child) {
    return jui_frame_overlay_of(&engine->frame, child) < jui_overlay_cap;
}

static uint32_t size_of(const JuiEngine *engine, const PartsBuilt *built, uint32_t child) {
    return lifted(engine, child) ? 0 : scroll_along(engine->frame.size[child], built->axis);
}

static uint32_t start_of(const JuiEngine *engine, const PartsBuilt *built, uint32_t child) {
    uint32_t near = child;
    while (near < built->last && lifted(engine, near)) {
        near++;
    }
    while (near > built->first && lifted(engine, near)) {
        near--;
    }
    return scroll_along(engine->frame.point[near], built->axis) + (near < child ? size_of(engine, built, near) : 0);
}

static uint32_t place_at(const JuiEngine *engine, const PartsBuilt *built, uint32_t child) {
    return engine->frame.shift[built->list] + start_of(engine, built, child) - start_of(engine, built, built->first);
}

static uint32_t mean_of(const JuiEngine *engine, const PartsBuilt *built) {
    uint32_t steps = built->last - built->first;
    uint32_t span = steps > 0 ? place_at(engine, built, built->last) - place_at(engine, built, built->first) : size_of(engine, built, built->last);
    return span > steps ? span / (steps > 0 ? steps : 1) : 1;
}

static uint32_t scaled(uint32_t value, uint32_t part, uint32_t whole) {
    return whole > 0 ? jui_unsigned_of((uint64_t)value * part / whole) : 0;
}

static uint32_t mean_known(const JuiAnchor *anchor) {
    return sdk_left(anchor->mean);
}

static uint32_t place_of(const JuiAnchor *anchor) {
    return sdk_top(anchor->mean);
}

static void scale_of(const JuiEngine *engine, const PartsBuilt *built, Scale *scale) {
    uint32_t place = place_at(engine, built, built->last);
    *scale = place > 0 ? (Scale){place, built->last_index} : (Scale){mean_of(engine, built), 1};
}

void anchor_shift(JuiEngine *engine, uint32_t node, int64_t delta) {
    uint32_t offset = jui_unsigned_part(jui_frame_scrolled(engine, node) + delta);
    bool pressed = delta != 0 && engine->drag.pressed && jui_frame_stands(&engine->frame, node, engine->drag.place);
    jui_frame_scroll_to(engine, node, pressed ? scroll_shifted(&engine->drag, offset) : offset);
}

static uint32_t first_place(JuiEngine *engine, const PartsBuilt *built, JuiScroll *scroll) {
    const JuiAnchor *anchor = jui_frame_anchor(engine, built->list);
    uint32_t back = anchor->index > built->index ? anchor->index - built->index : 0;
    uint32_t near = parts_min(back, built->last - built->first);
    uint32_t mean = mean_of(engine, built);
    int64_t place = (int64_t)anchor->place - place_at(engine, built, built->first + near) - (int64_t)(back - near) * mean;
    int64_t guess = (int64_t)built->index * mean;
    bool from_guess = back > near || place_of(anchor) != place_known;
    if (built->index == 0 || place < (from_guess ? guess / halves : built->index)) {
        anchor_shift(engine, built->list, guess - place);
        place = guess;
        from_guess = true;
    }
    scroll->guessed = from_guess && built->index > 0 ? place_guessed : place_known;
    return jui_unsigned_part(place);
}

static void leap(const JuiEngine *engine, const PartsBuilt *built, uint32_t offset, JuiAnchor *anchor) {
    Scale scale;
    scale_of(engine, built, &scale);
    uint32_t index = parts_min(scaled(offset, scale.items, scale.place), built->total - 1);
    *anchor = (JuiAnchor){index, 0, scaled(scale.place, index, scale.items), 0};
}

static bool finger_down(const JuiEngine *engine) {
    return engine->drag.held || jui_engine_gliding(engine);
}

uint32_t anchor_key(const JuiEngine *engine, uint32_t node) {
    bool in_use = jui_frame_scrolled(engine, node) > 0 || finger_down(engine) || engine->focus.keyboard == jui_focus_shown;
    return in_use ? jui_frame_anchor(engine, node)->key : 0;
}

static bool finger_on(const JuiEngine *engine, uint32_t list) {
    const JuiScroll *scroll = jui_frame_scroll_of(&engine->frame, list);
    SdkPoint inner = 0;
    bool under = scroll != 0 && jui_scroll_point(&engine->frame, scroll, engine->drag.mouse, &inner);
    return finger_down(engine) && (under || jui_frame_anchor(engine, list)->key != 0);
}

static bool keyboard_on(const JuiEngine *engine, uint32_t list) {
    uint32_t focused = engine->focus.keyboard == jui_focus_shown ? parts_focused_node(engine) : jui_row_none;
    return focused != jui_row_none && jui_frame_within(&engine->frame, focused, list);
}

static void look(const JuiEngine *engine, const PartsBuilt *built, uint32_t offset, JuiAnchor *anchor) {
    uint32_t child = built->last;
    while (child > built->first && place_at(engine, built, child) > offset) {
        child--;
    }
    bool keyed = offset > 0 || finger_on(engine, built->list) || keyboard_on(engine, built->list);
    *anchor = (JuiAnchor){built->index + child - built->first, keyed ? parts_item_key(engine, child) : 0, place_at(engine, built, child), 0};
}

static bool may_hide(const JuiEngine *engine, uint32_t from, uint32_t end) {
    const JuiFrame *frame = &engine->frame;
    bool free = frame->crowd == 0 && frame->overlay_count == 0;
    for (uint32_t child = from; child < end && free; child++) {
        free = frame->item[child] != engine->focus.item || !parts_holds_focus(engine, frame->row[child]);
    }
    return free;
}

static void hide(JuiFrame *frame, uint32_t from, uint32_t end) {
    for (uint32_t child = from; child < end; child++) {
        jui_frame_hide(frame, child);
    }
}

static void move_up(JuiFrame *frame, const PartsBuilt *built, uint32_t seen) {
    uint32_t step = scroll_along(frame->point[seen], built->axis) - scroll_along(frame->point[built->first], built->axis);
    SdkPoint back = built->axis == sdk_axis_horizontal ? sdk_point(step, 0) : sdk_point(0, step);
    for (uint32_t child = seen; child <= built->last; child++) {
        frame->point[child] -= back;
    }
    for (uint32_t child = built->first; child < seen; child++) {
        frame->point[child] = frame->point[seen];
    }
}

static bool fills_the_window(const JuiEngine *engine, const PartsBuilt *built, uint32_t seen) {
    const JuiFrame *frame = &engine->frame;
    bool ends = built->last + 1 == frame->first[built->list] + frame->count[built->list];
    return ends && (seen + jui_list_window <= built->last + 1 || built->last_index + 1 == built->total);
}

static void hide_above(JuiEngine *engine, const PartsBuilt *built, uint32_t limit) {
    uint32_t offset = parts_min(jui_frame_scrolled(engine, built->list), limit);
    JuiAnchor seen_anchor;
    look(engine, built, offset, &seen_anchor);
    uint32_t seen = built->first + seen_anchor.index - built->index;
    uint32_t end = built->last + 1;
    uint32_t tail = parts_min(seen + jui_list_window, end);
    if (fills_the_window(engine, built, seen) && may_hide(engine, built->first, seen) && may_hide(engine, tail, end)) {
        engine->frame.shift[built->list] = place_at(engine, built, seen);
        move_up(&engine->frame, built, seen);
        hide(&engine->frame, built->first, seen);
        hide(&engine->frame, tail, end);
    }
}

static void reckon(JuiEngine *engine, JuiScroll *scroll, const PartsBuilt *built) {
    Scale scale;
    scale_of(engine, built, &scale);
    scroll->content = scaled(scale.place, built->total - 1, scale.items) + size_of(engine, built, built->last);
    scroll->remainder = scroll_along(engine->frame.point[built->first], scroll->axis) - scroll_along(scroll->rect.point, scroll->axis);
    if (place_of(jui_frame_anchor(engine, built->list)) >= place_at_end) {
        jui_frame_scroll_to(engine, built->list, jui_scroll_limit(scroll));
    }
}

void anchor_register(JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t axis) {
    JuiFrame *frame = &engine->frame;
    JuiScroll *scroll = jui_frame_scroll_add(frame, node, rect, axis);
    if (scroll == 0) {
        return;
    }
    if (frame->count[node] > 0) {
        PartsBuilt built;
        parts_built(engine, node, axis, &built);
        frame->shift[node] = 0;
        frame->shift[node] = first_place(engine, &built, scroll);
        reckon(engine, scroll, &built);
        hide_above(engine, &built, jui_scroll_limit(scroll));
        parts_built(engine, node, axis, &built);
        reckon(engine, scroll, &built);
    }
    jui_frame_scroll_clamp(engine, scroll);
}

static uint32_t place_wanted(const JuiEngine *engine, const PartsBuilt *built, Reach reach) {
    if (built->last_index + 1 >= built->total) {
        return place_known;
    }
    if (reach.limit > 0 && reach.offset == reach.limit) {
        return place_at_end;
    }
    return reach.offset < place_at(engine, built, built->last) + size_of(engine, built, built->last) ? place_known : place_guessed;
}

static uint32_t mean_kept(const JuiEngine *engine, const PartsBuilt *built, uint32_t place) {
    bool needed = jui_frame_scrolled(engine, built->list) > 0 || engine->frame.crowd > 0;
    return needed ? sdk_point(mean_of(engine, built), place) : 0;
}

static uint32_t pick_anchor(JuiEngine *engine, const PartsBuilt *built, Reach reach, JuiAnchor *anchor) {
    uint32_t wanted = place_wanted(engine, built, reach);
    if (wanted != place_known) {
        leap(engine, built, reach.offset, anchor);
    } else {
        look(engine, built, reach.offset, anchor);
    }
    return wanted;
}

static bool settle(JuiEngine *engine, JuiScroll *scroll, bool final) {
    PartsBuilt built;
    parts_built(engine, scroll->node, scroll->axis, &built);
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t offset = parts_min(jui_frame_scrolled(engine, built.list), limit);
    uint32_t place = engine->frame.shift[built.list];
    if (final && offset < place) {
        offset = place;
        scroll->offset = place;
    }
    JuiAnchor anchor;
    uint32_t wanted = pick_anchor(engine, &built, (Reach){offset, limit}, &anchor);
    anchor.mean = mean_kept(engine, &built, wanted | scroll->guessed);
    jui_frame_keep_scroll(engine, built.list, offset, &anchor);
    return anchor.index != built.index || offset < place;
}

static bool lists_items(const JuiEngine *engine, uint32_t node) {
    return engine->frame.count[node] > 0 && parts_is_list(engine, engine->frame.row[node]);
}

static bool anchors_settle(JuiEngine *engine, bool final) {
    JuiFrame *frame = &engine->frame;
    bool again = false;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        JuiScroll *scroll = &frame->scrolls[i];
        again = (lists_items(engine, scroll->node) ? settle(engine, scroll, final) : turn_settle(engine, scroll)) || again;
    }
    return again;
}

bool layout_unsettled(JuiEngine *engine, bool final) {
    bool again = engine->overlay_evicted || (engine->frame.crowd < jui_list_window && crowd_short(engine) != jui_row_none);
    engine->overlay_evicted = false;
    again = anchors_settle(engine, final) || again;
    return (!final && hold_settle(engine)) || again;
}

void anchor_slide(JuiEngine *engine, uint32_t node, uint32_t offset) {
    JuiAnchor none = {0, 0, 0, jui_frame_is_pane(&engine->frame, node) ? 1 : 0};
    const JuiAnchor *anchor = lists_items(engine, node) ? jui_frame_anchor(engine, node) : &none;
    jui_frame_keep_scroll(engine, node, offset, anchor);
    (void)anchors_settle(engine, false);
}

void anchor_hold(JuiEngine *engine) {
    (void)anchors_settle(engine, false);
}

void anchor_top(JuiEngine *engine, uint32_t node) {
    JuiAnchor anchor = {0, 0, 0, sdk_point(mean_known(jui_frame_anchor(engine, node)), place_known)};
    jui_frame_keep_scroll(engine, node, 0, &anchor);
}

static uint32_t steps_back(const JuiAnchor *anchor, uint32_t offset, uint32_t factor) {
    uint32_t mean = mean_known(anchor);
    if (anchor->place <= offset) {
        return 0;
    }
    return mean > 0 ? parts_min(1 + (anchor->place - offset - 1) * factor / mean, anchor->index) : anchor->index;
}

uint32_t anchor_start(JuiEngine *engine, uint32_t node, uint32_t count, uint32_t found) {
    JuiAnchor anchor = *jui_frame_anchor(engine, node);
    uint32_t offset = jui_frame_scrolled(engine, node);
    uint32_t index = parts_min(found != jui_row_none ? found : anchor.index, count > 0 ? count - 1 : 0);
    if (index != anchor.index || found == jui_row_none) {
        anchor.mean |= sdk_point(0, place_guessed);
        anchor.index = index;
    }
    jui_frame_keep_scroll(engine, node, offset, &anchor);
    return index - steps_back(&anchor, offset, engine->frame.ahead ? back_factor : 1);
}

static void go_to_place(JuiEngine *engine, const PartsBuilt *built, uint32_t index, uint32_t extra) {
    const JuiScroll *scroll = jui_frame_scroll_of(&engine->frame, built->list);
    Scale scale;
    scale_of(engine, built, &scale);
    bool shown = index >= built->index && index <= built->last_index;
    uint32_t place = shown ? place_at(engine, built, built->first + index - built->index) : scaled(scale.place, index, scale.items);
    JuiAnchor anchor = {index, 0, place, sdk_point(mean_of(engine, built), shown ? scroll->guessed : place_guessed)};
    jui_frame_keep_scroll(engine, built->list, jui_unsigned_part((int64_t)place + extra), &anchor);
}

bool anchor_go(JuiEngine *engine, uint32_t node, uint32_t index) {
    const JuiScroll *scroll = jui_frame_scroll_of(&engine->frame, node);
    if (scroll == 0 || !lists_items(engine, node)) {
        return false;
    }
    PartsBuilt built;
    parts_built(engine, node, scroll->axis, &built);
    uint32_t place = place_at(engine, &built, built.first);
    if (index + 1 == built.index && place > 0) {
        jui_frame_scroll_to(engine, node, place - 1);
        return true;
    }
    uint32_t before = jui_frame_scrolled(engine, node);
    go_to_place(engine, &built, index, 0);
    return jui_frame_scrolled(engine, node) != before;
}

static uint32_t held_extra(const JuiEngine *engine, const JuiScroll *scroll, uint32_t held, JuiRect rect) {
    uint32_t axis = scroll->axis;
    int64_t top = (int64_t)scroll_along(rect.point, axis) - scroll_along(engine->frame.point[held], axis);
    int64_t past = top + scroll_along(rect.size, axis) - scroll_along(scroll->rect.size, axis);
    return parts_min(jui_unsigned_part(past), jui_unsigned_part(top));
}

bool anchor_reveal_held(JuiEngine *engine, const JuiScroll *scroll, uint32_t node, JuiRect rect) {
    uint32_t held = scroll->row == 0 ? parts_list_held(engine, scroll->node) : jui_row_none;
    if (held == jui_row_none || !jui_frame_within(&engine->frame, node, held)) {
        return false;
    }
    PartsBuilt built;
    parts_built(engine, scroll->node, scroll->axis, &built);
    uint32_t index = parts_list_position(engine, held);
    if (index == jui_row_none || (index + 1 >= built.index && index <= built.last_index)) {
        return false;
    }
    engine->drag.gliding = false;
    go_to_place(engine, &built, index, held_extra(engine, scroll, held, rect));
    return true;
}
