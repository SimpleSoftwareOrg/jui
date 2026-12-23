#include "parts.h"

#include "core/frame/panels.h"

enum {
    right_button = 2
};

static bool reaches(const JuiFrame *frame, uint32_t node, JuiRect rect, SdkPoint point) {
    SdkPoint inner = point;
    return jui_frame_content_point(frame, node, point, &inner) && parts_inside(rect, inner);
}

static uint32_t target_of_at(const JuiFrame *frame, SdkPoint point, const JuiTarget *only) {
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = frame->target_count; i > floor; i--) {
        const JuiTarget *target = &frame->targets[i - 1];
        SdkPoint inner = point;
        bool seen = jui_frame_content_point(frame, target->node, point, &inner);
        bool asked = only == 0 ? seen : target->node == only->node;
        if (asked && parts_inside(target->rect, inner)) {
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
        JuiRect rect;
        if (above && lifted->first_target >= floor && jui_frame_overlay_rect(frame, i, &rect) && parts_inside(rect, point)) {
            return lifted->caller;
        }
    }
    return jui_row_none;
}

uint32_t jui_engine_target_at(const JuiEngine *engine, SdkPoint point) {
    uint32_t index = target_of_at(&engine->frame, point, 0);
    return panel_at(&engine->frame, point, index) == jui_row_none ? index : jui_row_none;
}

static SdkPoint relative(const JuiFrame *frame, const JuiTarget *target, SdkPoint point) {
    SdkPoint inner = point;
    bool seen = jui_frame_content_point(frame, target->node, point, &inner);
    (void)seen;
    return sdk_point(sdk_left(inner) - sdk_left(target->rect.point), sdk_top(inner) - sdk_top(target->rect.point));
}

static void focus_on(JuiEngine *engine, const JuiTarget *target) {
    if (engine->focus.row != target->row || engine->focus.item != target->item) {
        scopes_notice(engine, target);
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

static JuiLongPress held_on(const JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    JuiLongPress held = {pointer->time, pointer->point, {0, 0}, jui_row_none, 0, engine->long_press.part, true, false};
    if (target != 0) {
        held.origin = jui_frame_origin(&engine->frame, target->node);
        held.row = target->row;
        held.item = target->item;
    }
    return held;
}

static void arm_long_press(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    engine->long_press = held_on(engine, target, pointer);
    engine->press_shown.unseen = true;
}

static uint32_t part_at(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    return target != 0 ? parts_event(engine, target->node, sdk_event_part, relative(&engine->frame, target, point)) : 0;
}

static bool context_press(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    return parts_bubble(engine, target->node, sdk_event_context, relative(&engine->frame, target, point)) != 0;
}

static void press_target(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    uint32_t kept = engine->focus.row == target->row ? engine->focus.anchor : jui_row_none;
    focus_on(engine, target);
    uint32_t anchor = engine->focus.anchor;
    if ((pointer->buttons & right_button) != 0) {
        bool opened = context_press(engine, target, pointer->point);
        (void)opened;
        return;
    }
    engine->focus.pressed_row = target->row;
    engine->focus.caret_reveal = true;
    arm_long_press(engine, target, pointer);
    bool used = parts_bubble(engine, target->node, sdk_event_press, relative(&engine->frame, target, pointer->point)) != 0;
    if (!collection_press(engine, target, kept) && !used) {
        engine->focus.pressed_row = jui_row_none;
    }
    select_press(engine, target, pointer, anchor);
}

static void press_on(JuiEngine *engine, const JuiTarget *target, uint32_t panel, const PointerInput *pointer) {
    engine->focus.keyboard = false;
    overlays_dismiss_outside(engine, target != 0 ? target->node : panel);
    if (target != 0) {
        press_target(engine, target, pointer);
    } else if (panel == jui_row_none) {
        engine->focus.row = jui_row_none;
    }
}

static const JuiTarget *held_target(const JuiFrame *frame, const JuiLongPress *held, SdkPoint *point) {
    uint32_t first = parts_target_of(frame, held->row, held->item);
    if (first == jui_row_none) {
        return 0;
    }
    JuiShift now = jui_frame_origin(frame, frame->targets[first].node);
    int64_t left = (int64_t)sdk_left(held->point) + now.across - held->origin.across;
    int64_t top = (int64_t)sdk_top(held->point) + now.down - held->origin.down;
    if (left < 0 || left > sdk_pack_mask || top < 0 || top > sdk_pack_mask) {
        return 0;
    }
    *point = sdk_point(jui_unsigned_part(left), jui_unsigned_part(top));
    uint32_t index = target_of_at(frame, *point, &frame->targets[first]);
    return index != jui_row_none && panel_at(frame, *point, index) == jui_row_none ? &frame->targets[index] : 0;
}

static SdkPoint press_settled(JuiEngine *engine, const JuiTarget *target, uint32_t panel, const PointerInput *pointer) {
    JuiLongPress held = held_on(engine, target, pointer);
    PointerInput moved = *pointer;
    frame_now(engine);
    engine->input_unsettled = true;
    const JuiTarget *now = held_target(&engine->frame, &held, &moved.point);
    uint32_t around = now != 0 ? jui_row_none : panel_at(&engine->frame, pointer->point, jui_row_none);
    bool gone = now == 0 && (held.row != jui_row_none || (panel != jui_row_none && around == jui_row_none));
    if (!gone) {
        press_on(engine, now, around, &moved);
    }
    return moved.point;
}

static SdkPoint press(JuiEngine *engine, const PointerInput *pointer) {
    if (engine->frame.nodes == 0) {
        return pointer->point;
    }
    uint32_t index = target_of_at(&engine->frame, pointer->point, 0);
    uint32_t panel = panel_at(&engine->frame, pointer->point, index);
    const JuiTarget *target = index != jui_row_none && panel == jui_row_none ? &engine->frame.targets[index] : 0;
    engine->long_press.part = part_at(engine, target, pointer->point);
    if ((pointer->buttons & records_button_touch) != 0 && !capture_at(&engine->frame, pointer->point)) {
        arm_long_press(engine, target, pointer);
        engine->long_press.finger = true;
    } else if (engine->data_unsettled) {
        return press_settled(engine, target, panel, pointer);
    } else {
        press_on(engine, target, panel, pointer);
    }
    return pointer->point;
}

static void press_held(JuiEngine *engine, uint64_t time) {
    JuiLongPress held = engine->long_press;
    SdkPoint point = held.point;
    const JuiTarget *target = held_target(&engine->frame, &held, &point);
    bool gone = target == 0 && held.row != jui_row_none;
    if (held.armed && held.finger && !gone) {
        PointerInput pointer = {jui_pointer_down, point, 0, time, 0, 0};
        bool unseen = engine->press_shown.unseen;
        press_on(engine, target, target != 0 ? jui_row_none : panel_at(&engine->frame, pointer.point, jui_row_none), &pointer);
        engine->press_shown.unseen = unseen;
        engine->long_press = held;
    }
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

static void release(JuiEngine *engine, const PointerInput *pointer) {
    engine->focus.selecting = false;
    hold_unseen(engine);
    uint32_t index = parts_target_of(&engine->frame, engine->focus.pressed_row, engine->focus.item);
    engine->focus.pressed_row = jui_row_none;
    if (index != jui_row_none) {
        const JuiTarget *target = &engine->frame.targets[index];
        const JuiLongPress *held = &engine->long_press;
        bool stays = held->finger && pointer->time < held->down + jui_long_press_us && select_near(held->point, pointer->point);
        bool inside = stays || reaches(&engine->frame, target->node, target->rect, pointer->point);
        uint32_t handled = parts_event(engine, target->node, sdk_event_release, inside ? 1 : 0);
        (void)handled;
        if (inside) {
            collection_release(engine, target, pointer->modifiers);
        }
    }
}

void parts_cancel_press(JuiEngine *engine) {
    uint32_t index = parts_target_of(&engine->frame, engine->focus.pressed_row, engine->focus.item);
    engine->focus.pressed_row = jui_row_none;
    if (index != jui_row_none) {
        uint32_t handled = parts_event(engine, engine->frame.targets[index].node, sdk_event_release, 0);
        (void)handled;
    }
}

void input_activate(JuiEngine *engine, uint32_t index, SdkPoint point) {
    const JuiTarget *target = &engine->frame.targets[index];
    PointerInput tap = {.phase = jui_pointer_down, .point = point, .time = engine->clock};
    overlays_dismiss_outside(engine, target->node);
    engine->long_press.part = part_at(engine, target, point);
    press_target(engine, target, &tap);
    engine->long_press.armed = false;
    engine->press_shown.unseen = false;
    release(engine, &tap);
}

static void hover_clear(JuiEngine *engine) {
    engine->focus.hover_row = jui_row_none;
    engine->focus.hover_item = jui_row_none;
    engine->focus.hover_at = sdk_hover_none;
}

static void hover(JuiEngine *engine, SdkPoint point) {
#ifdef JUI_FRAME_COST
    uint64_t target_started = frame_cost_now();
    uint32_t index = target_of_at(&engine->frame, point, 0);
    frame_cost_hit_done(target_started);
#else
    uint32_t index = target_of_at(&engine->frame, point, 0);
#endif
    index = panel_at(&engine->frame, point, index) == jui_row_none ? index : jui_row_none;
    index = bar_hover(engine, point) ? jui_row_none : index;
    if (index == jui_row_none) {
        hover_clear(engine);
        return;
    }
    const JuiTarget *target = &engine->frame.targets[index];
    engine->focus.hover_row = target->row;
    engine->focus.hover_item = target->item;
    engine->focus.hover_at = relative(&engine->frame, target, point);
}

static void mouse_at(JuiEngine *engine, SdkPoint point) {
    engine->drag.mouse = point;
    engine->drag.mouse_known = true;
}

bool input_hover_again(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    if (!drag->hover_again || drag->held) {
        return false;
    }
    drag->hover_again = false;
    if (!drag->mouse_known) {
        return false;
    }
    JuiFocus before = engine->focus;
    hover(engine, drag->mouse);
    const JuiFocus *now = &engine->focus;
    return before.hover_row != now->hover_row || before.hover_item != now->hover_item || before.hover_at != now->hover_at;
}

static void free_hover(JuiEngine *engine, SdkPoint point) {
    engine->drag.hovering = engine->drag.hovering || !engine->drag.held;
    if (!engine->drag.held) {
        mouse_at(engine, point);
    }
    hover(engine, point);
    if (engine->drag.held && (!engine->drag.hovering || engine->focus.hover_row != engine->focus.pressed_row)) {
        hover_clear(engine);
    }
}

static void leave(JuiEngine *engine) {
    bool held = engine->drag.held;
    engine->drag.held = false;
    engine->drag.mouse_known = false;
    hover_clear(engine);
    bar_leave(engine);
    if (!held) {
        return;
    }
    capture_release(engine);
    pan_release(engine);
    bool dragged = scroll_release(engine, engine->clock);
    (void)dragged;
    parts_cancel_press(engine);
}

static bool rests(const JuiEngine *engine, SdkPoint point) {
    const JuiLongPress *held = &engine->long_press;
    uint32_t index = held->finger ? target_of_at(&engine->frame, point, 0) : jui_row_none;
    const JuiTarget *target = index != jui_row_none ? &engine->frame.targets[index] : 0;
    bool inside = target != 0 && target->row == held->row && target->item == held->item && !parts_edits_text(&engine->frame, target->node);
    return inside || select_near(point, engine->drag.mouse);
}

static void hold_on(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    SdkPoint within = relative(&engine->frame, target, point);
    if (!select_hold(engine, target, point) && (collection_hold(engine, target) || parts_context_held(engine, target, within))) {
        parts_cancel_press(engine);
    }
}

static void hold(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiLongPress *held = &engine->long_press;
    held->armed = held->armed && rests(engine, point);
    if (held->armed && time >= held->down + jui_long_press_us) {
        press_held(engine, time);
        SdkPoint pressed = held->point;
        const JuiTarget *target = held_target(&engine->frame, held, &pressed);
        held->armed = false;
        if (target != 0) {
            hold_on(engine, target, pressed);
        }
    }
}

void input_tick(JuiEngine *engine) {
    if (engine->wake_at != 0 && engine->clock >= engine->wake_at) {
        engine->wake_at = 0;
    }
}

static void move(JuiEngine *engine, const PointerInput *pointer) {
    if (capture_move(engine, pointer->point)) {
        engine->long_press.armed = false;
    } else if (bar_move(engine, pointer)) {
        engine->long_press.armed = false;
    } else if (select_drag(engine, pointer->point)) {
        engine->long_press.armed = false;
    } else if (pan_move(engine, pointer->point)) {
        engine->long_press.armed = false;
    } else if (!scroll_move(engine, pointer->point, pointer->time)) {
        free_hover(engine, pointer->point);
        hold(engine, pointer->point, pointer->time);
    } else {
        engine->long_press.armed = false;
        hover_clear(engine);
    }
}

static bool catches(JuiEngine *engine, const PointerInput *pointer) {
    const JuiDrag *drag = &engine->drag;
    const JuiScroll *moving = jui_engine_gliding(engine) ? scroll_of_place(&engine->frame, drag->place) : 0;
    scroll_press(engine, pointer->point, pointer->time);
    return moving && drag->pressed && scroll_of_place(&engine->frame, drag->place) == moving;
}

static void pointer_down(JuiEngine *engine, const PointerInput *pointer) {
    engine->drag.held = true;
    engine->drag.mouse_known = engine->drag.mouse_known && engine->drag.mouse == pointer->point;
    engine->drag.mouse = pointer->point;
    if (bar_press(engine, pointer)) {
        engine->focus.keyboard = false;
        return;
    }
    bool caught = catches(engine, pointer);
    pan_press(engine, pointer->point);
    SdkPoint pressed = press(engine, pointer);
    engine->long_press.armed = engine->long_press.armed && !(caught && engine->long_press.finger);
    if (capture_press(engine, pressed)) {
        engine->drag.pressed = false;
    }
}

static void pointer_up(JuiEngine *engine, const PointerInput *pointer) {
    engine->drag.held = false;
    engine->drag.mouse = pointer->point;
    engine->drag.hover_again = engine->drag.hover_again || engine->capture.active || engine->drag.pan.active;
    capture_release(engine);
    pan_release(engine);
    if (bar_release(engine)) {
        engine->drag.bar = parts_nowhere;
        if (engine->preferences_record.scroll == records_scroll_desktop) {
            hover(engine, pointer->point);
        }
        return;
    }
    bool dragged = scroll_release(engine, pointer->time);
    engine->focus.pressed_row = dragged ? jui_row_none : engine->focus.pressed_row;
    if (dragged && (engine->drag.hovering || engine->preferences_record.scroll == records_scroll_desktop)) {
        hover(engine, pointer->point);
    }
    release(engine, pointer);
}

static void time_press(JuiEngine *engine, const PointerInput *pointer) {
    bool lifts = pointer->phase == jui_pointer_up;
    if (lifts || (pointer->phase == jui_pointer_move && select_near(pointer->point, engine->drag.mouse))) {
        hold(engine, pointer->point, pointer->time);
    }
    if (lifts) {
        press_held(engine, pointer->time);
    }
    engine->long_press.armed = engine->long_press.armed && pointer->phase == jui_pointer_move;
}

void input_pointer(JuiEngine *engine, const PointerInput *pointer) {
    jui_frame_enter(engine);
    time_press(engine, pointer);
    if (pointer->phase == jui_pointer_down) {
        pointer_down(engine, pointer);
    } else if (pointer->phase == jui_pointer_up) {
        pointer_up(engine, pointer);
    } else if (pointer->phase == jui_pointer_scroll) {
        scroll_input(engine, pointer->point, pointer->amount);
    } else if (pointer->phase == jui_pointer_leave) {
        leave(engine);
    } else {
        move(engine, pointer);
    }
}

static bool history_key(JuiEngine *engine, uint32_t key, uint32_t from) {
    if (key != sdk_key_undo && key != sdk_key_redo) {
        return false;
    }
    JuiEditState state;
    if (jui_frame_edit_state(engine, &state) && (state.flags & sdk_editor_masked) != 0) {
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

static uint32_t paging_key(const JuiEngine *engine, uint32_t key, uint32_t from) {
    if (key != sdk_key_space || jui_frame_editor_at(engine, from)) {
        return key;
    }
    return (engine->input_modifiers & records_modifier_shift) != 0 ? sdk_key_page_up : sdk_key_page_down;
}

void input_key(JuiEngine *engine, uint32_t key) {
    jui_frame_enter(engine);
    engine->focus.keyboard = true;
    engine->focus.hover_at = sdk_hover_none;
    if (key == sdk_key_tab || key == sdk_key_back_tab) {
        tab_move(engine, key == sdk_key_back_tab);
        return;
    }
    uint32_t index = parts_target_of(&engine->frame, engine->focus.row, engine->focus.item);
    uint32_t from = index != jui_row_none ? engine->frame.targets[index].node : jui_row_none;
    if (jui_frame_editor_at(engine, from) && jui_frame_editor_key(engine, key)) {
        engine->focus.caret_reveal = true;
        return;
    }
    from = from == jui_row_none && key == sdk_key_escape ? escape_from(engine) : from;
    if (parts_bubble(engine, from, sdk_event_key, key) == 0 && !history_key(engine, key, from)) {
        bool scrolled = scroll_key(engine, paging_key(engine, key, from));
        (void)scrolled;
    }
}

uint32_t parts_focused_target(const JuiEngine *engine) {
    return parts_target_of(&engine->frame, engine->focus.row, engine->focus.item);
}

void input_focus_target(JuiEngine *engine, uint32_t index) {
    if (index < engine->frame.target_count) {
        focus_on(engine, &engine->frame.targets[index]);
    }
}

void input_focus_shown(JuiEngine *engine, uint32_t index) {
    input_focus_target(engine, index);
    engine->focus.select_all = true;
    scroll_reveal(engine, index);
}
