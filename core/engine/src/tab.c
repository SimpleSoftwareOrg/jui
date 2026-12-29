#include "parts.h"

#include "core/components/basic/basic.h"
#include "core/frame/panels.h"

typedef struct { uint64_t key; uint32_t index; } Order;
enum { rank_bits = JUI_ORDER_RANK_BITS, index_bits = JUI_ORDER_INDEX_BITS, place_bits = sdk_pack_shift + sdk_pack_shift + index_bits };

static uint32_t preorder[jui_frame_node_cap];

static uint32_t next_outside(const JuiFrame *frame, uint32_t node) {
    for (uint32_t depth = 0; node != 0 && node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        uint32_t parent = frame->parent[node];
        if (parent >= frame->nodes) {
            return jui_row_none;
        }
        if (node + 1 < frame->first[parent] + frame->count[parent]) {
            return node + 1;
        }
        node = parent;
    }
    return jui_row_none;
}

__attribute__((noinline)) static void rank_paint_order(const JuiEngine *engine, uint32_t *layer_rank) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = 0;
    for (uint32_t rank = 0; node < frame->nodes && rank < frame->nodes; rank++) {
        preorder[node] = rank;
        node = frame->count[node] > 0 ? frame->first[node] : next_outside(frame, node);
    }
    uint32_t order[jui_overlay_cap];
    uint32_t count = overlays_order(engine, order);
    layer_rank[jui_overlay_cap] = 0;
    for (uint32_t i = 0; i < count; i++) {
        layer_rank[order[i]] = i + 1;
    }
}

static bool reads_after(SdkPoint point, SdkPoint place) {
    return sdk_top(point) > sdk_top(place) || (sdk_top(point) == sdk_top(place) && sdk_left(point) > sdk_left(place));
}

static uint32_t insert_rank(const JuiFrame *frame, uint32_t node, SdkPoint place) {
    if (frame->count[node] == 0) {
        return preorder[node] + 1;
    }
    if (frame->parent[node] < frame->nodes && frame->row[frame->parent[node]] == frame->row[node]) {
        return frame->nodes + 1;
    }
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        if (reads_after(frame->point[child], place)) {
            return preorder[child];
        }
    }
    uint32_t after = next_outside(frame, node);
    return after == jui_row_none ? frame->nodes : preorder[after];
}

static uint32_t layer_of(const JuiFrame *frame, const uint32_t *layer_rank, uint32_t node) {
    uint32_t owner = jui_frame_owner(frame, node);
    return layer_rank[owner < jui_overlay_cap ? owner : jui_overlay_cap];
}

static uint64_t place_key(const JuiFrame *frame, const uint32_t *layer_rank, uint32_t node, SdkPoint point) {
    uint64_t layer = layer_of(frame, layer_rank, node);
    uint64_t place = (uint64_t)sdk_top(point) << sdk_pack_shift | sdk_left(point);
    uint64_t rank = layer << rank_bits | insert_rank(frame, node, point);
    return ((rank << sdk_pack_shift << sdk_pack_shift | place) << index_bits) + 1;
}

__attribute__((noinline)) static uint64_t order_key(const JuiFrame *frame, const uint32_t *layer_rank, uint32_t index) {
    return place_key(frame, layer_rank, frame->targets[index].node, frame->targets[index].rect.point) + index;
}

static bool better(const Order *candidate, const Order *best, uint64_t current, bool backward) {
    bool beyond = backward ? candidate->key < current : candidate->key > current;
    bool closer = best->index == jui_row_none || (backward ? candidate->key > best->key : candidate->key < best->key);
    return beyond && closer;
}

typedef struct {
    uint32_t skip;
    uint32_t inside;
    bool shown;
    const uint32_t *layer_rank;
} TabSearch;

__attribute__((minsize)) static bool searched(const JuiEngine *engine, uint32_t index, const TabSearch *search) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->targets[index].node;
    if (jui_frame_host(frame, node) != node) {
        return false;
    }
    if (search->skip != jui_row_none && scopes_beside(frame, node, search->skip)) {
        return false;
    }
    if (search->inside != jui_row_none && !jui_frame_within(frame, node, search->inside)) {
        return false;
    }
    return (!search->shown || scroll_target_shown(engine, index)) && scopes_allow(engine, node) && collection_tab_stop(engine, index);
}

static uint32_t next_target(const JuiEngine *engine, uint64_t current, bool backward, const TabSearch *search) {
    const JuiFrame *frame = &engine->frame;
    Order best = {0, jui_row_none};
    for (uint32_t i = 0; i < frame->target_count; i++) {
        Order candidate = {order_key(frame, search->layer_rank, i), i};
        if (better(&candidate, &best, current, backward) && searched(engine, i, search)) {
            best = candidate;
        }
    }
    return best.index;
}

typedef struct {
    uint64_t key;
    uint32_t side;
} Spot;

enum { side_before = 0, side_at = 1, side_after = 2, tab_ahead = 1, tab_back = 2 };

typedef struct {
    Spot from;
    Spot toward;
    bool wrapped;
    bool backward;
    uint32_t inside;
    const uint32_t *layer_rank;
} Leap;

typedef struct {
    Spot spot;
    uint32_t node;
    uint32_t index;
} Gap;

typedef struct {
    uint64_t low;
    uint64_t high;
} Span;

static bool spot_less(const Spot *one, const Spot *two) {
    return one->key < two->key || (one->key == two->key && one->side < two->side);
}

__attribute__((noinline)) static bool ahead(const Leap *leap, const Spot *spot, const Spot *start) {
    return leap->backward ? spot_less(spot, start) : spot_less(start, spot);
}

static bool nearer(const Leap *leap, const Spot *spot, const Gap *best) {
    if (best->node == jui_row_none) {
        return true;
    }
    bool lapped = !ahead(leap, spot, &leap->from);
    bool best_lapped = !ahead(leap, &best->spot, &leap->from);
    return lapped == best_lapped ? ahead(leap, &best->spot, spot) : best_lapped;
}

static bool tab_stop(const JuiEngine *engine, uint32_t index) {
    return scopes_allow(engine, engine->frame.targets[index].node) && collection_tab_stop(engine, index);
}

typedef struct {
    uint32_t node;
    uint32_t held;
} SpanNodes;

static void list_span(const JuiEngine *engine, const uint32_t *layer_rank, SpanNodes nodes, Span *span) {
    const JuiFrame *frame = &engine->frame;
    *span = (Span){UINT64_MAX, 0};
    for (uint32_t i = 0; i < frame->target_count; i++) {
        uint32_t target = frame->targets[i].node;
        bool apart = (nodes.held == jui_row_none || !jui_frame_within(frame, target, nodes.held)) &&
                     jui_frame_owner(frame, target) == jui_frame_owner(frame, nodes.node);
        if (apart && jui_frame_within(frame, target, nodes.node) && tab_stop(engine, i)) {
            uint64_t key = order_key(frame, layer_rank, i);
            span->low = key < span->low ? key : span->low;
            span->high = key > span->high ? key : span->high;
        }
    }
}

static bool virtual_list(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    bool list = page_basic_kind(engine, node) == jui_basic_list;
    return list && jui_frame_scroll_of(frame, node) != 0 && jui_frame_selection_of(frame, node) == jui_row_none;
}

__attribute__((noinline, minsize)) static void consider(const Leap *leap, const Gap *gap, Gap *best) {
    bool past_from = ahead(leap, &gap->spot, &leap->from);
    bool short_of_toward = ahead(leap, &leap->toward, &gap->spot);
    bool crossed = leap->wrapped ? past_from || short_of_toward : past_from && short_of_toward;
    if (crossed && nearer(leap, &gap->spot, best)) {
        *best = *gap;
    }
}

static void held_gaps(const JuiEngine *engine, uint32_t held, const Leap *leap, Gap *best) {
    Span span = {UINT64_MAX, 0};
    if (held != jui_row_none) {
        list_span(engine, leap->layer_rank, (SpanNodes){held, jui_row_none}, &span);
    }
    if (span.high == 0) {
        return;
    }
    uint32_t node = engine->frame.parent[held];
    uint32_t index = parts_list_position(engine, held);
    uint32_t end = parts_list_count(engine, node) - 1;
    Gap before = {{span.low, side_before}, node, leap->backward && index > 0 ? index - 1 : 0};
    Gap after = {{span.high, side_after}, node, leap->backward ? end : index};
    if (!leap->backward || index > 0) {
        consider(leap, &before, best);
    }
    if (leap->backward || index < end) {
        consider(leap, &after, best);
    }
}

static void list_gaps(const JuiEngine *engine, uint32_t node, const Leap *leap, Gap *best) {
    uint32_t held = parts_list_held(engine, node);
    held_gaps(engine, held, leap, best);
    Span span;
    list_span(engine, leap->layer_rank, (SpanNodes){node, held}, &span);
    if (span.high == 0) {
        return;
    }
    PartsBuilt built;
    parts_built(engine, node, sdk_axis_vertical, &built);
    if (built.index > 0) {
        Gap leading = {{span.low, side_before}, node, leap->backward ? built.index - 1 : 0};
        consider(leap, &leading, best);
    }
    if (built.last_index + 1 < built.total) {
        Gap trailing = {{span.high, side_after}, node, leap->backward ? built.total - 1 : built.index + 1};
        consider(leap, &trailing, best);
    }
}

static bool held_at_gap(JuiEngine *engine, const Leap *leap) {
    Gap best = {{0, side_at}, jui_row_none, 0};
    for (uint32_t node = 0; node < engine->frame.nodes; node++) {
        bool meant = leap->inside == jui_row_none || jui_frame_within(&engine->frame, node, leap->inside);
        if (meant && virtual_list(engine, node)) {
            list_gaps(engine, node, leap, &best);
        }
    }
    if (best.node == jui_row_none || !anchor_go(engine, best.node, best.index)) {
        return false;
    }
    engine->focus.tab_pending = leap->backward ? tab_back : tab_ahead;
    return true;
}

static uint32_t still_there(const JuiEngine *engine) {
    return jui_frame_find(&engine->frame, engine->focus.row, engine->focus.item);
}

static uint32_t opened_alone(const JuiEngine *engine) {
    bool alone = engine->focus.keyboard == jui_focus_opened && parts_focused_node(engine) == jui_row_none;
    return alone ? still_there(engine) : jui_row_none;
}

static uint64_t start_of(const JuiEngine *engine, bool left, const Leap *leap) {
    uint32_t node = left ? jui_row_none : opened_alone(engine);
    if (node != jui_row_none) {
        return ((uint64_t)layer_of(&engine->frame, leap->layer_rank, node) << rank_bits | preorder[node]) << place_bits;
    }
    bool nowhere = left || engine->focus.order == 0;
    uint64_t edge = leap->backward ? UINT64_MAX : 0;
    return nowhere ? edge : engine->focus.order;
}

static uint32_t next_stop(const JuiEngine *engine, uint32_t index, uint32_t skip, Leap *leap) {
    const JuiFrame *frame = &engine->frame;
    bool left = index == jui_row_none && skip != jui_row_none;
    uint64_t current = index != jui_row_none ? order_key(frame, leap->layer_rank, index) : start_of(engine, left, leap);
    TabSearch search = {skip, leap->inside, false, leap->layer_rank};
    TabSearch shown = {skip, leap->inside, left || engine->focus.row == jui_row_none, leap->layer_rank};
    uint32_t next = next_target(engine, current, leap->backward, &shown);
    next = next == jui_row_none ? next_target(engine, current, leap->backward, &search) : next;
    leap->wrapped = next == jui_row_none && leap->inside == jui_row_none;
    next = leap->wrapped ? next_target(engine, leap->backward ? UINT64_MAX : 0, leap->backward, &search) : next;
    leap->from = (Spot){current, side_at};
    leap->toward = (Spot){next != jui_row_none ? order_key(frame, leap->layer_rank, next) : (leap->backward ? 0 : UINT64_MAX), side_at};
    return next;
}

static bool lets_go(const JuiEngine *engine, const Leap *leap) {
    bool browser = (engine->viewport_record.device & records_device_browser) != 0;
    return browser && leap->wrapped && scopes_allow(engine, 0);
}

static bool step_held(JuiEngine *engine, const Leap *leap, uint32_t next, uint32_t skip) {
    bool open = next != jui_row_none || leap->inside != jui_row_none;
    return open && engine->focus.row != jui_row_none && skip == jui_row_none && held_at_gap(engine, leap);
}

static bool tab_step(JuiEngine *engine, uint32_t index, uint32_t skip, Leap *leap) {
    uint32_t next = next_stop(engine, index, skip, leap);
    if (step_held(engine, leap, next, skip)) {
        return true;
    }
    if (index != jui_row_none && lets_go(engine, leap)) {
        next = skip != jui_row_none ? index : jui_row_none;
        engine->focus.row = jui_row_none;
        engine->focus.order = 0;
    }
    if (next != jui_row_none) {
        input_focus_shown(engine, next);
        engine->focus.by_tab = true;
    }
    return next != jui_row_none;
}

static uint32_t opener_of(const JuiEngine *engine, const JuiLeft *left) {
    const JuiFrame *frame = &engine->frame;
    bool keep = left->opener != jui_row_none && (left->items || jui_frame_within(frame, frame->targets[left->opener].node, left->caller));
    return keep ? left->opener : input_first_within(engine, left->caller, false);
}

static bool tab_leaves(JuiEngine *engine, const JuiLeft *left, uint32_t *index, bool backward) {
    uint32_t from = *index;
    overlays_dismiss_tab(engine, left->mark);
    *index = opener_of(engine, left);
    if (!backward || left->items || *index == jui_row_none || *index == from) {
        return false;
    }
    input_focus_shown(engine, *index);
    return true;
}

static bool tab_through(JuiEngine *engine, uint32_t *index, uint32_t *skip, Leap *leap) {
    uint32_t node = parts_focused_node(engine);
    JuiLeft left;
    scopes_left_by_tab(engine, node, &left);
    for (uint32_t depth = 0; left.mark != jui_row_none && depth < jui_scope_cap; depth++) {
        leap->inside = left.mark;
        bool inside = jui_frame_within(&engine->frame, node, left.mark);
        if ((inside && tab_step(engine, *index, *skip, leap)) || tab_leaves(engine, &left, index, leap->backward)) {
            return true;
        }
        *skip = left.mark;
        node = *index != jui_row_none ? engine->frame.targets[*index].node : jui_row_none;
        scopes_left_by_tab(engine, node, &left);
    }
    return false;
}

static uint32_t tab_start(const JuiEngine *engine, uint32_t *skip) {
    const JuiFrame *frame = &engine->frame;
    uint32_t index = parts_target_of(frame, engine->focus.row, engine->focus.item);
    uint32_t parent = index != jui_row_none ? frame->parent[frame->targets[index].node] : jui_row_none;
    bool lifted = parent < frame->nodes && jui_frame_overlay_of(frame, parent) < jui_overlay_cap;
    uint32_t owner = lifted ? parts_target_of(frame, frame->row[parent], frame->item[parent]) : jui_row_none;
    if (owner == jui_row_none || engine->focus.by_tab) {
        return index;
    }
    *skip = parent;
    return owner;
}

void tab_move(JuiEngine *engine, bool backward) {
    frame_cost_tab_start();
    uint32_t layer_rank[jui_overlay_cap + 1];
    rank_paint_order(engine, layer_rank);
    uint32_t skip = jui_row_none;
    uint32_t index = tab_start(engine, &skip);
    Leap leap = {{0, side_at}, {0, side_at}, false, backward, jui_row_none, layer_rank};
    if (!tab_through(engine, &index, &skip, &leap)) {
        leap.inside = jui_row_none;
        (void)tab_step(engine, index, skip, &leap);
    }
    frame_cost_tab_end();
}

bool tab_resume(JuiEngine *engine) {
    uint32_t pending = engine->focus.tab_pending;
    engine->focus.tab_pending = 0;
    if (pending != 0) {
        tab_move(engine, pending == tab_back);
    }
    return pending != 0;
}

uint32_t input_first_within(const JuiEngine *engine, uint32_t node, bool wrong) {
    const JuiFrame *frame = &engine->frame;
    uint32_t layer_rank[jui_overlay_cap + 1];
    rank_paint_order(engine, layer_rank);
    Order best = {0, jui_row_none};
    for (uint32_t i = 0; i < frame->target_count; i++) {
        Order candidate = {order_key(frame, layer_rank, i), i};
        bool asked = !wrong || (frame->marks.asks[frame->targets[i].node] & jui_asks_mending) != 0;
        bool inside = asked && jui_frame_within(frame, frame->targets[i].node, node);
        if (inside && better(&candidate, &best, 0, false)) {
            best = candidate;
        }
    }
    return best.index;
}

static void focus_clear(JuiEngine *engine) {
    engine->focus.row = jui_row_none;
    engine->focus.item = jui_row_none;
    engine->focus.list = jui_row_none;
    engine->focus.caret = 0;
    engine->focus.anchor = 0;
    engine->focus.was_shown = false;
}

static uint32_t hidden_parent_target(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    if (!engine->focus.was_shown || !jui_frame_hidden(frame, node)) {
        return jui_row_none;
    }
    uint32_t owner = jui_frame_owner(frame, node);
    for (uint32_t walked = frame->parent[node]; walked < frame->nodes; walked = frame->parent[walked]) {
        uint32_t index = !jui_frame_hidden(frame, walked) && jui_frame_owner(frame, walked) == owner && scopes_allow(engine, walked)
                             ? parts_target_of(frame, frame->row[walked], frame->item[walked])
                             : jui_row_none;
        if (index != jui_row_none) {
            return index;
        }
    }
    return jui_row_none;
}

static void note_within(JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t parent = frame->parent[node];
    bool lifted = parent < frame->nodes && jui_frame_overlay_of(frame, parent) < jui_overlay_cap;
    engine->focus.within_row = lifted ? frame->row[parent] : jui_row_none;
    engine->focus.within_item = lifted ? frame->item[parent] : jui_row_none;
}

static uint32_t within_target(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    if (engine->focus.within_row == jui_row_none) {
        return jui_row_none;
    }
    uint32_t parent = jui_frame_find(frame, engine->focus.within_row, engine->focus.within_item);
    bool open = parent != jui_row_none && scopes_allow(engine, parent);
    return open ? parts_target_of(frame, engine->focus.within_row, engine->focus.within_item) : jui_row_none;
}

static uint64_t place_left(const JuiEngine *engine, const uint32_t *layer_rank) {
    const JuiFrame *frame = &engine->frame;
    uint32_t list = frame->gone_from;
    if (list == jui_row_none) {
        return engine->focus.order & ~(((uint64_t)1 << place_bits) - 1);
    }
    uint32_t end = frame->first[list] + frame->count[list];
    uint32_t node = frame->first[list];
    while (node < end && frame->index[node] < frame->gone_index) {
        node++;
    }
    node = node < end ? node : next_outside(frame, list);
    uint64_t rank = node != jui_row_none ? preorder[node] + 1 : frame->nodes + 1;
    return ((uint64_t)layer_of(frame, layer_rank, list) << rank_bits | rank) << place_bits;
}

static void focus_lost(JuiEngine *engine, const uint32_t *layer_rank) {
    uint32_t there = still_there(engine);
    uint32_t around = there != jui_row_none ? hidden_parent_target(engine, there) : within_target(engine);
    if (around != jui_row_none) {
        input_focus_target(engine, around);
        if (there == jui_row_none) {
            engine->focus.caret = UINT32_MAX;
            engine->focus.anchor = UINT32_MAX;
        }
        engine->focus.order = order_key(&engine->frame, layer_rank, around);
        return;
    }
    openers_leave(engine);
    engine->focus.order = there != jui_row_none ? 0 : place_left(engine, layer_rank);
    focus_clear(engine);
}

bool tab_fixup(JuiEngine *engine) {
    if (engine->focus.row == jui_row_none || opened_alone(engine) != jui_row_none || openers_due(engine)) {
        return false;
    }
    uint32_t layer_rank[jui_overlay_cap + 1];
    rank_paint_order(engine, layer_rank);
    const JuiFrame *frame = &engine->frame;
    uint32_t index = parts_focused_target(engine);
    uint32_t node = parts_focused_node(engine);
    if (node == jui_row_none) {
        focus_lost(engine, layer_rank);
        return true;
    }
    note_within(engine, node);
    engine->focus.was_shown = true;
    engine->focus.muted = engine->focus.muted || (index == jui_row_none && engine->focus.finger);
    engine->focus.order = index != jui_row_none ? order_key(frame, layer_rank, index) : place_key(frame, layer_rank, node, frame->point[node]);
    return false;
}
