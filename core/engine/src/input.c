#include "parts.h"

bool parts_inside(JuiRect rect, SdkPoint point) {
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    return left >= sdk_left(rect.point) && top >= sdk_top(rect.point) && left - sdk_left(rect.point) < sdk_width(rect.size) &&
           top - sdk_top(rect.point) < sdk_height(rect.size);
}

enum {
    right_button = 2,
    halves = 2
};

static bool reaches(const JuiFrame *frame, uint32_t node, JuiRect rect, SdkPoint point) {
    SdkPoint inner = point;
    return jui_frame_content_point(frame, node, point, &inner) && parts_inside(rect, inner);
}

static uint32_t target_at(const JuiFrame *frame, SdkPoint point) {
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = frame->target_count; i > floor; i--) {
        if (reaches(frame, frame->targets[i - 1].node, frame->targets[i - 1].rect, point)) {
            return i - 1;
        }
    }
    return jui_row_none;
}

static uint32_t panel_at(const JuiFrame *frame, SdkPoint point, uint32_t index) {
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *lifted = &frame->overlays[i];
        bool above = index == jui_row_none || index < lifted->first_target;
        if (lifted->boxed != 0 && above && lifted->first_target >= floor && parts_inside(lifted->box, point)) {
            return lifted->caller;
        }
    }
    return jui_row_none;
}

static uint32_t target_of(const JuiFrame *frame, uint32_t row, uint32_t item) {
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].row == row && frame->targets[i].item == item) {
            return i;
        }
    }
    return jui_row_none;
}

static SdkPoint relative(const JuiFrame *frame, const JuiTarget *target, SdkPoint point) {
    SdkPoint inner = point;
    bool seen = jui_frame_content_point(frame, target->node, point, &inner);
    (void)seen;
    return sdk_point(sdk_left(inner) - sdk_left(target->rect.point), sdk_top(inner) - sdk_top(target->rect.point));
}

static void focus_on(JuiEngine *engine, const JuiTarget *target) {
    if (engine->focus.row != target->row || engine->focus.item != target->item) {
        engine->focus.row = target->row;
        engine->focus.item = target->item;
        engine->focus.caret = 0;
        engine->focus.anchor = 0;
        engine->focus.compose_start = 0;
        engine->focus.compose_end = 0;
    }
    engine->focus.selecting = false;
    engine->focus.select_all = false;
}

static void arm_long_press(JuiEngine *engine, const JuiTarget *target, SdkPoint point, uint64_t time) {
    JuiLongPress *held = &engine->long_press;
    held->armed = true;
    held->down = time;
    held->point = point;
    held->row = target->row;
    held->item = target->item;
}

static void context_press(const JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    uint32_t used = parts_bubble(engine, target->node, sdk_event_context, relative(&engine->frame, target, point));
    (void)used;
}

static void press_target(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    uint32_t kept = engine->focus.row == target->row ? engine->focus.anchor : jui_row_none;
    focus_on(engine, target);
    uint32_t anchor = engine->focus.anchor;
    if ((pointer->buttons & right_button) != 0) {
        context_press(engine, target, pointer->point);
        return;
    }
    engine->focus.pressed_row = target->row;
    engine->focus.caret_reveal = true;
    engine->press_shown.unseen = true;
    SdkPoint origin = relative(&engine->frame, target, pointer->point);
    engine->focus.press = (JuiPress){true, true, false, false, target->row, target->item, origin, engine->clock, engine->clock};
    arm_long_press(engine, target, pointer->point, pointer->time);
    bool used = parts_bubble(engine, target->node, sdk_event_press, relative(&engine->frame, target, pointer->point)) != 0;
    if (!collection_press(engine, target, kept) && !used) {
        engine->focus.pressed_row = jui_row_none;
        engine->focus.press.live = false;
    }
    select_press(engine, target, pointer, anchor);
}

static void press(JuiEngine *engine, const PointerInput *pointer) {
    uint32_t index = target_at(&engine->frame, pointer->point);
    uint32_t panel = panel_at(&engine->frame, pointer->point, index);
    engine->focus.keyboard = false;
    overlays_dismiss_outside(engine, panel != jui_row_none || index == jui_row_none ? panel : engine->frame.targets[index].node);
    if (panel != jui_row_none) {
        return;
    }
    if (index == jui_row_none) {
        engine->focus.row = jui_row_none;
        return;
    }
    press_target(engine, &engine->frame.targets[index], pointer);
}

static void hold_unseen(JuiEngine *engine) {
    JuiPressShown *shown = &engine->press_shown;
    if (shown->unseen && engine->focus.pressed_row != jui_row_none) {
        JuiPressShown held = {engine->focus.pressed_row, engine->focus.item, false, true, false};
        *shown = held;
    }
}

void input_press_frame(JuiEngine *engine) {
    JuiPressShown *shown = &engine->press_shown;
    shown->unseen = false;
    if (shown->held && shown->drawn) {
        shown->held = false;
    } else if (shown->held) {
        shown->drawn = true;
        engine->wake_at = engine->clock + 1;
    }
}

static void let_go(JuiEngine *engine, bool clicked) {
    JuiPress *press = &engine->focus.press;
    if (press->held) {
        press->clicked = clicked;
        press->up_at = engine->clock;
        press->held = false;
    }
}

static void release(JuiEngine *engine, const PointerInput *pointer) {
    engine->focus.selecting = false;
    hold_unseen(engine);
    uint32_t index = target_of(&engine->frame, engine->focus.pressed_row, engine->focus.item);
    engine->focus.pressed_row = jui_row_none;
    if (index != jui_row_none) {
        const JuiTarget *target = &engine->frame.targets[index];
        bool inside = reaches(&engine->frame, target->node, target->rect, pointer->point);
        let_go(engine, inside);
        uint32_t handled = parts_event(engine, target->node, sdk_event_release, inside ? 1 : 0);
        (void)handled;
        if (inside) {
            collection_release(engine, target, pointer->modifiers);
        }
    }
    let_go(engine, false);
}

void parts_cancel_press(JuiEngine *engine) {
    uint32_t index = target_of(&engine->frame, engine->focus.pressed_row, engine->focus.item);
    engine->focus.pressed_row = jui_row_none;
    let_go(engine, false);
    if (index != jui_row_none) {
        uint32_t handled = parts_event(engine, engine->frame.targets[index].node, sdk_event_release, 0);
        (void)handled;
    }
}

static uint32_t deepest_at(const JuiFrame *frame, SdkPoint point) {
    for (uint32_t node = frame->nodes; node > 0; node--) {
        JuiRect rect = {frame->point[node - 1], frame->size[node - 1]};
        if (reaches(frame, node - 1, rect, point)) {
            return node - 1;
        }
    }
    return jui_row_none;
}

static uint32_t offer_scroll(JuiEngine *engine, uint32_t node, uint32_t stop, uint32_t amount) {
    while (node != jui_row_none && node != stop && parts_event(engine, node, sdk_event_scroll, amount) == 0) {
        node = engine->frame.parent[node];
    }
    return node;
}

static void scroll(JuiEngine *engine, SdkPoint point, uint32_t amount) {
    uint32_t stop = scroll_owner(engine, point, amount);
    uint32_t node = offer_scroll(engine, deepest_at(&engine->frame, point), stop, amount);
    if (node != jui_row_none && node != stop) {
        return;
    }
    if (!scroll_wheel(engine, point, amount) && node == stop) {
        offer_scroll(engine, stop, jui_row_none, amount);
    }
}

static void hover(JuiEngine *engine, SdkPoint point) {
    uint32_t index = target_at(&engine->frame, point);
    index = panel_at(&engine->frame, point, index) == jui_row_none ? index : jui_row_none;
    index = bar_hover(engine, point) ? jui_row_none : index;
    engine->focus.hover_row = index == jui_row_none ? jui_row_none : engine->frame.targets[index].row;
    engine->focus.hover_item = index == jui_row_none ? jui_row_none : engine->frame.targets[index].item;
}

static void leave(JuiEngine *engine) {
    engine->focus.hover_row = jui_row_none;
    engine->focus.hover_item = jui_row_none;
    bar_leave(engine);
    bool dragged = scroll_release(engine, engine->clock);
    (void)dragged;
    parts_cancel_press(engine);
}

static uint32_t distance(uint32_t first, uint32_t second) {
    return first > second ? first - second : second - first;
}

static void hold(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiLongPress *held = &engine->long_press;
    bool moved = distance(sdk_left(point), sdk_left(held->point)) > jui_scroll_slop || distance(sdk_top(point), sdk_top(held->point)) > jui_scroll_slop;
    held->armed = held->armed && !moved;
    if (held->armed && time >= held->down + jui_long_press_us) {
        uint32_t index = target_of(&engine->frame, held->row, held->item);
        held->armed = false;
        parts_cancel_press(engine);
        const JuiTarget *target = index != jui_row_none ? &engine->frame.targets[index] : 0;
        if (target != 0 && !select_hold(engine, target, held->point) && !collection_hold(engine, target)) {
            uint32_t used = parts_bubble(engine, target->node, sdk_event_context, relative(&engine->frame, target, held->point));
            (void)used;
        }
    }
}

void input_tick(JuiEngine *engine) {
    jui_frame_enter(engine);
    if (engine->long_press.armed) {
        hold(engine, engine->long_press.point, engine->clock);
    }
    bar_tick(engine);
    if (engine->wake_at != 0 && engine->clock >= engine->wake_at) {
        engine->wake_at = 0;
    }
}

static void move(JuiEngine *engine, const PointerInput *pointer) {
    if (bar_move(engine, pointer)) {
        engine->long_press.armed = false;
    } else if (select_drag(engine, pointer->point)) {
        engine->long_press.armed = false;
    } else if (!scroll_move(engine, pointer->point, pointer->time)) {
        hover(engine, pointer->point);
        hold(engine, pointer->point, pointer->time);
    } else {
        engine->long_press.armed = false;
        engine->focus.hover_row = jui_row_none;
        engine->focus.hover_item = jui_row_none;
    }
}

static void pointer_down(JuiEngine *engine, const PointerInput *pointer) {
    if (bar_press(engine, pointer)) {
        engine->focus.keyboard = false;
        return;
    }
    scroll_press(engine, pointer->point, pointer->time);
    press(engine, pointer);
}

static void pointer_up(JuiEngine *engine, const PointerInput *pointer) {
    if (bar_release(engine)) {
        engine->drag.bar_row = jui_row_none;
        if (engine->preferences_record.scroll == records_scroll_desktop) {
            hover(engine, pointer->point);
        }
        return;
    }
    bool dragged = scroll_release(engine, pointer->time);
    engine->focus.pressed_row = dragged ? jui_row_none : engine->focus.pressed_row;
    if (dragged) {
        hover(engine, pointer->point);
    }
    release(engine, pointer);
}

void input_pointer(JuiEngine *engine, const PointerInput *pointer) {
    jui_frame_enter(engine);
    engine->long_press.armed = engine->long_press.armed && pointer->phase == jui_pointer_move;
    if (pointer->phase == jui_pointer_down) {
        pointer_down(engine, pointer);
    } else if (pointer->phase == jui_pointer_up) {
        pointer_up(engine, pointer);
    } else if (pointer->phase == jui_pointer_scroll) {
        scroll(engine, pointer->point, pointer->amount);
    } else if (pointer->phase == jui_pointer_leave) {
        leave(engine);
    } else {
        move(engine, pointer);
    }
}

typedef struct {
    uint64_t key;
    uint32_t index;
} Order;

enum {
    rank_bits = 11,
    index_bits = 8
};

static uint32_t preorder[jui_frame_node_cap];
static uint32_t layer_rank[jui_overlay_cap + 1];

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

static void rank_paint_order(const JuiEngine *engine) {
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
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        if (reads_after(frame->point[child], place)) {
            return preorder[child];
        }
    }
    uint32_t after = next_outside(frame, node);
    return after == jui_row_none ? frame->nodes : preorder[after];
}

static uint64_t order_key(const JuiFrame *frame, uint32_t index) {
    uint32_t node = frame->targets[index].node;
    uint32_t owner = jui_frame_owner(frame, node);
    uint64_t layer = layer_rank[owner < jui_overlay_cap ? owner : jui_overlay_cap];
    SdkPoint point = frame->targets[index].rect.point;
    uint64_t place = (uint64_t)sdk_top(point) << sdk_pack_shift | sdk_left(point);
    uint64_t rank = layer << rank_bits | insert_rank(frame, node, point);
    return ((rank << sdk_pack_shift << sdk_pack_shift | place) << index_bits | index) + 1;
}

static bool better(Order candidate, Order best, uint64_t current, bool backward) {
    bool beyond = backward ? candidate.key < current : candidate.key > current;
    bool closer = best.index == jui_row_none || (backward ? candidate.key > best.key : candidate.key < best.key);
    return beyond && closer;
}

typedef struct {
    uint32_t skip;
    bool shown;
} TabSearch;

static uint32_t next_target(const JuiEngine *engine, uint64_t current, bool backward, TabSearch search) {
    const JuiFrame *frame = &engine->frame;
    Order best = {0, jui_row_none};
    for (uint32_t i = 0; i < frame->target_count; i++) {
        Order candidate = {order_key(frame, i), i};
        bool outside = search.skip == jui_row_none || !jui_frame_within(frame, frame->targets[i].node, search.skip);
        bool seen = !search.shown || scroll_target_shown(engine, i);
        bool allowed = outside && seen && scopes_allow(engine, frame->targets[i].node) && collection_tab_stop(engine, i);
        best = allowed && better(candidate, best, current, backward) ? candidate : best;
    }
    return best.index;
}

static uint32_t tab_out(JuiEngine *engine, uint32_t *index) {
    const JuiFrame *frame = &engine->frame;
    uint32_t left = *index != jui_row_none ? scopes_left_by_tab(engine, frame->targets[*index].node) : jui_scope_cap;
    if (left == jui_scope_cap) {
        return jui_row_none;
    }
    const JuiScope *scope = &engine->scopes[left];
    uint32_t inside = frame->targets[*index].node;
    for (uint32_t i = 0; i < frame->scope_mark_count; i++) {
        uint32_t node = frame->scope_marks[i].node;
        inside = frame->row[node] == scope->row && frame->item[node] == scope->item ? node : inside;
    }
    overlays_dismiss_tab(engine, frame->targets[*index].node);
    *index = target_of(frame, scope->opener_row, scope->opener_item);
    return inside;
}

static void move_focus(JuiEngine *engine, bool backward) {
    const JuiFrame *frame = &engine->frame;
    rank_paint_order(engine);
    uint32_t index = target_of(frame, engine->focus.row, engine->focus.item);
    TabSearch search = {tab_out(engine, &index), false};
    uint64_t current = index != jui_row_none ? order_key(frame, index) : backward ? UINT64_MAX : 0;
    TabSearch shown = {search.skip, index == jui_row_none};
    uint32_t next = next_target(engine, current, backward, shown);
    next = next == jui_row_none ? next_target(engine, current, backward, search) : next;
    if (next == jui_row_none) {
        next = next_target(engine, backward ? UINT64_MAX : 0, backward, search);
    }
    if (next != jui_row_none) {
        focus_on(engine, &frame->targets[next]);
        engine->focus.select_all = true;
        scroll_reveal(engine, next);
    }
}

static bool history_key(JuiEngine *engine, uint32_t key, uint32_t from) {
    if (key != sdk_key_undo && key != sdk_key_redo) {
        return false;
    }
    bool focused = from != jui_row_none;
    uint32_t surface = focused ? jui_component_surface(&engine->tables, engine->frame.row[from]) : engine->history.surface;
    return key == sdk_key_undo ? jui_frame_undo(engine, surface) : jui_frame_redo(engine, surface);
}

static uint32_t escape_from(const JuiEngine *engine) {
    uint32_t caller = overlays_top_caller(engine);
    return caller != jui_row_none ? caller : engine->frame.escape_node;
}

void input_key(JuiEngine *engine, uint32_t key) {
    jui_frame_enter(engine);
    engine->focus.keyboard = true;
    if (key == sdk_key_tab || key == sdk_key_back_tab) {
        move_focus(engine, key == sdk_key_back_tab);
        return;
    }
    uint32_t index = target_of(&engine->frame, engine->focus.row, engine->focus.item);
    uint32_t from = index != jui_row_none ? engine->frame.targets[index].node : jui_row_none;
    if (jui_frame_editor_at(engine, from) && jui_frame_editor_key(engine, key)) {
        return;
    }
    from = from == jui_row_none && key == sdk_key_escape ? escape_from(engine) : from;
    uint32_t handled = parts_bubble(engine, from, sdk_event_key, key);
    if (handled == 0 && !history_key(engine, key, from)) {
        bool scrolled = scroll_key(engine, key);
        (void)scrolled;
    }
}

uint32_t parts_focused_target(const JuiEngine *engine) {
    return target_of(&engine->frame, engine->focus.row, engine->focus.item);
}

void input_text(JuiEngine *engine, uint32_t code_point) {
    jui_frame_enter(engine);
    uint32_t index = target_of(&engine->frame, engine->focus.row, engine->focus.item);
    if (index != jui_row_none) {
        uint32_t handled = parts_event(engine, engine->frame.targets[index].node, sdk_event_text, code_point);
        (void)handled;
    }
}

void input_context(JuiEngine *engine) {
    jui_frame_enter(engine);
    engine->focus.keyboard = true;
    uint32_t index = target_of(&engine->frame, engine->focus.row, engine->focus.item);
    if (index != jui_row_none) {
        const JuiTarget *target = &engine->frame.targets[index];
        SdkPoint middle = sdk_point(sdk_width(target->rect.size) / halves, sdk_height(target->rect.size) / halves);
        uint32_t used = parts_bubble(engine, target->node, sdk_event_context, middle);
        (void)used;
    }
}

uint32_t input_first_within(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    rank_paint_order(engine);
    Order best = {0, jui_row_none};
    for (uint32_t i = 0; i < frame->target_count; i++) {
        Order candidate = {order_key(frame, i), i};
        bool inside = jui_frame_within(frame, frame->targets[i].node, node);
        best = inside && better(candidate, best, 0, false) ? candidate : best;
    }
    return best.index;
}

void input_focus_target(JuiEngine *engine, uint32_t index) {
    if (index < engine->frame.target_count) {
        focus_on(engine, &engine->frame.targets[index]);
    }
}
