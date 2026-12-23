#include "item_keys.h"

enum {
    halves = 2,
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

static uint32_t size_of(const JuiEngine *engine, const PartsBuilt *built, uint32_t child) {
    return scroll_along(engine->frame.size[child], built->axis);
}

static uint32_t place_at(const JuiEngine *engine, const PartsBuilt *built, uint32_t child) {
    const JuiFrame *frame = &engine->frame;
    return frame->shift[built->list] + scroll_along(frame->point[child], built->axis) - scroll_along(frame->point[built->first], built->axis);
}

static uint32_t mean_of(const JuiEngine *engine, const PartsBuilt *built) {
    uint32_t steps = built->last - built->first;
    uint32_t span = steps > 0 ? place_at(engine, built, built->last) - place_at(engine, built, built->first) : size_of(engine, built, built->last);
    return span > steps ? span / (steps > 0 ? steps : 1) : 1;
}

static uint32_t scaled(uint32_t value, uint32_t part, uint32_t whole) {
    return whole > 0 ? jui_unsigned_of((uint64_t)value * part / whole) : 0;
}

static uint32_t mean_known(JuiAnchor anchor) {
    return sdk_left(anchor.mean);
}

static uint32_t place_of(JuiAnchor anchor) {
    return sdk_top(anchor.mean);
}

static Scale scale_of(const JuiEngine *engine, const PartsBuilt *built) {
    uint32_t place = place_at(engine, built, built->last);
    return place > 0 ? (Scale){place, built->last_index} : (Scale){mean_of(engine, built), 1};
}

static void shift_by(JuiEngine *engine, uint32_t node, int64_t delta) {
    JuiDrag *drag = &engine->drag;
    if (jui_frame_stands(&engine->frame, node, drag->place)) {
        drag->start_offset = jui_unsigned_part(drag->start_offset + delta);
    }
    jui_frame_scroll_to(engine, node, jui_unsigned_part(jui_frame_scrolled(engine, node) + delta));
}

static uint32_t first_place(JuiEngine *engine, const PartsBuilt *built, JuiScroll *scroll) {
    JuiAnchor anchor = jui_frame_anchor(engine, built->list);
    uint32_t back = anchor.index > built->index ? anchor.index - built->index : 0;
    uint32_t near = parts_min(back, built->last - built->first);
    uint32_t mean = mean_of(engine, built);
    int64_t place = (int64_t)anchor.place - place_at(engine, built, built->first + near) - (int64_t)(back - near) * mean;
    int64_t guess = (int64_t)built->index * mean;
    bool from_guess = back > near || place_of(anchor) != place_known;
    if (built->index == 0 || place < (from_guess ? guess / halves : built->index)) {
        shift_by(engine, built->list, guess - place);
        place = guess;
        from_guess = true;
    }
    scroll->guessed = from_guess && built->index > 0 ? place_guessed : place_known;
    return jui_unsigned_part(place);
}

void anchor_register(JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t axis) {
    JuiFrame *frame = &engine->frame;
    JuiScroll *scroll = jui_frame_scroll_add(frame, node, rect, axis);
    if (scroll == 0) {
        return;
    }
    if (frame->count[node] > 0) {
        PartsBuilt built = parts_built(engine, node, axis);
        frame->shift[node] = first_place(engine, &built, scroll);
        Scale scale = scale_of(engine, &built);
        scroll->content = scaled(scale.place, built.total - 1, scale.items) + size_of(engine, &built, built.last);
        scroll->remainder = scroll_along(frame->point[built.first], axis) - scroll_along(rect.point, axis);
    }
    if (place_of(jui_frame_anchor(engine, node)) >= place_at_end) {
        jui_frame_scroll_to(engine, node, jui_scroll_limit(scroll));
    }
    jui_frame_scroll_clamp(engine, scroll);
}

static JuiAnchor leap(const JuiEngine *engine, const PartsBuilt *built, uint32_t offset) {
    Scale scale = scale_of(engine, built);
    uint32_t index = parts_min(scaled(offset, scale.items, scale.place), built->total - 1);
    return (JuiAnchor){index, 0, scaled(scale.place, index, scale.items), 0};
}

static JuiAnchor look(const JuiEngine *engine, const PartsBuilt *built, uint32_t offset) {
    uint32_t child = built->last;
    while (child > built->first && place_at(engine, built, child) > offset) {
        child--;
    }
    return (JuiAnchor){built->index + child - built->first, offset > 0 ? engine->frame.item[child] : 0, place_at(engine, built, child), 0};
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

static bool settle(JuiEngine *engine, JuiScroll *scroll, bool final) {
    PartsBuilt built = parts_built(engine, scroll->node, scroll->axis);
    uint32_t limit = jui_scroll_limit(scroll);
    uint32_t offset = parts_min(jui_frame_scrolled(engine, built.list), limit);
    uint32_t place = engine->frame.shift[built.list];
    if (final && offset < place) {
        offset = place;
        scroll->offset = offset;
    }
    uint32_t wanted = place_wanted(engine, &built, (Reach){offset, limit});
    JuiAnchor anchor = wanted != place_known ? leap(engine, &built, offset) : look(engine, &built, offset);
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
        again = (lists_items(engine, frame->scrolls[i].node) && settle(engine, &frame->scrolls[i], final)) || again;
    }
    return again;
}

bool layout_unsettled(JuiEngine *engine, bool final) {
    bool again = engine->overlay_evicted || (engine->frame.crowd < jui_list_window && crowd_short(engine) != jui_row_none);
    engine->overlay_evicted = false;
    return anchors_settle(engine, final) || again;
}

void anchor_slide(JuiEngine *engine, uint32_t node, uint32_t offset) {
    jui_frame_scroll_to(engine, node, offset);
    (void)anchors_settle(engine, false);
}

void anchor_top(JuiEngine *engine, uint32_t node) {
    JuiAnchor anchor = {0, 0, 0, sdk_point(mean_known(jui_frame_anchor(engine, node)), place_known)};
    jui_frame_keep_scroll(engine, node, 0, &anchor);
}

static uint32_t steps_back(JuiAnchor anchor, uint32_t offset) {
    uint32_t mean = mean_known(anchor);
    if (anchor.place <= offset) {
        return 0;
    }
    return mean > 0 ? parts_min(1 + (anchor.place - offset - 1) / mean, anchor.index) : anchor.index;
}

uint32_t anchor_start(JuiEngine *engine, uint32_t node, uint32_t count, const ItemSource *source) {
    JuiAnchor anchor = jui_frame_anchor(engine, node);
    uint32_t offset = jui_frame_scrolled(engine, node);
    uint32_t found = source != 0 && anchor.key != 0 ? item_found(engine, source, anchor.index, anchor.key) : anchor.index;
    uint32_t index = parts_min(found != jui_row_none ? found : anchor.index, count > 0 ? count - 1 : 0);
    if (index != anchor.index || found == jui_row_none) {
        anchor.mean |= sdk_point(0, place_guessed);
        anchor.index = index;
    }
    jui_frame_keep_scroll(engine, node, offset, &anchor);
    return index - steps_back(anchor, offset);
}

bool anchor_go(JuiEngine *engine, uint32_t node, uint32_t index) {
    const JuiScroll *scroll = jui_frame_scroll_of(&engine->frame, node);
    if (scroll == 0 || !lists_items(engine, node)) {
        return false;
    }
    PartsBuilt built = parts_built(engine, node, scroll->axis);
    uint32_t before = jui_frame_scrolled(engine, node);
    uint32_t place = place_at(engine, &built, built.first);
    if (index + 1 == built.index && place > 0) {
        jui_frame_scroll_to(engine, node, place - 1);
        return true;
    }
    Scale scale = scale_of(engine, &built);
    bool shown = index >= built.index && index <= built.last_index;
    place = shown ? place_at(engine, &built, built.first + index - built.index) : scaled(scale.place, index, scale.items);
    JuiAnchor anchor = {index, 0, place, sdk_point(mean_of(engine, &built), shown ? scroll->guessed : place_guessed)};
    jui_frame_keep_scroll(engine, node, place, &anchor);
    return place != before;
}
