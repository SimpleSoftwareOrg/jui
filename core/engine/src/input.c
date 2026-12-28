#include "press.h"

#include "core/frame/panels.h"

__attribute__((minsize)) uint32_t input_target_of_at(const JuiFrame *frame, SdkPoint point, const JuiTarget *only) {
    uint32_t floor = frame->modal_first <= frame->target_count ? frame->modal_first : 0;
    for (uint32_t i = frame->target_count; i > floor; i--) {
        const JuiTarget *target = &frame->targets[i - 1];
        SdkPoint inner = point;
        bool seen = jui_frame_content_point(frame, target->node, point, &inner);
        bool asked = only == 0 ? seen : target->row == only->row && target->item == only->item;
        if (asked && parts_inside(target->rect, inner)) {
            return i - 1;
        }
    }
    return jui_row_none;
}

uint32_t input_panel_at(const JuiFrame *frame, SdkPoint point, uint32_t index) {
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

__attribute__((minsize)) uint32_t jui_engine_target_at(const JuiEngine *engine, SdkPoint point) {
    uint32_t index = input_target_of_at(&engine->frame, point, 0);
    return input_panel_at(&engine->frame, point, index) == jui_row_none ? index : jui_row_none;
}

SdkPoint input_relative(const JuiFrame *frame, const JuiTarget *target, SdkPoint point) {
    SdkPoint inner = point;
    bool seen = jui_frame_content_point(frame, target->node, point, &inner);
    (void)seen;
    return sdk_point(sdk_left(inner) - sdk_left(target->rect.point), sdk_top(inner) - sdk_top(target->rect.point));
}

void input_focus_on(JuiEngine *engine, const JuiTarget *target) {
    if (engine->focus.row != target->row || engine->focus.item != target->item) {
        scopes_notice(engine, target);
        engine->focus.row = target->row;
        engine->focus.item = target->item;
        engine->focus.muted = false;
        engine->focus.caret = 0;
        engine->focus.anchor = 0;
        engine->focus.compose_start = 0;
        engine->focus.compose_end = 0;
    }
    engine->focus.selecting = false;
    engine->focus.select_all = false;
    engine->focus.was_shown = true;
}

static void hover_clear(JuiEngine *engine) {
    engine->focus.hover_row = jui_row_none;
    engine->focus.hover_item = jui_row_none;
    engine->focus.hover_at = sdk_hover_none;
}

__attribute__((minsize)) static void hover(JuiEngine *engine, SdkPoint point) {
#ifdef JUI_FRAME_COST
    uint64_t target_started = frame_cost_now();
    uint32_t index = input_target_of_at(&engine->frame, point, 0);
    frame_cost_hit_done(target_started);
#else
    uint32_t index = input_target_of_at(&engine->frame, point, 0);
#endif
    index = input_panel_at(&engine->frame, point, index) == jui_row_none ? index : jui_row_none;
    index = bar_hover(engine, point) ? jui_row_none : index;
    if (index == jui_row_none) {
        hover_clear(engine);
        return;
    }
    const JuiTarget *target = &engine->frame.targets[index];
    engine->focus.hover_row = target->row;
    engine->focus.hover_item = target->item;
    engine->focus.hover_at = input_relative(&engine->frame, target, point);
    engine->hover_pane = jui_frame_host(&engine->frame, target->node) != target->node;
}

static void mouse_at(JuiEngine *engine, SdkPoint point) {
    engine->drag.mouse = point;
    engine->drag.mouse_known = true;
}

void input_scrolled(JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    JuiDrag *drag = &engine->drag;
    uint32_t index = parts_target_of(frame, engine->focus.hover_row, engine->focus.hover_item);
    bool starts = drag->mouse_known && !drag->held && drag->hover_due <= engine->clock;
    if (starts && index != jui_row_none && jui_frame_within(frame, frame->targets[index].node, node)) {
        hover_clear(engine);
    }
    drag->hover_again = true;
    drag->hover_due = engine->clock + jui_hover_rest_us;
}

static bool hover_waits(const JuiDrag *drag) {
    return drag->hover_again && drag->mouse_known && !drag->held;
}

uint64_t input_hover_wake(const JuiEngine *engine) {
    return hover_waits(&engine->drag) ? engine->drag.hover_due : UINT64_MAX;
}

bool input_hover_again(JuiEngine *engine) {
    JuiDrag *drag = &engine->drag;
    if (!hover_waits(drag) || engine->clock < drag->hover_due) {
        return false;
    }
    JuiFocus before = engine->focus;
    drag->hover_again = false;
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
    const JuiPress *press = &engine->press;
    if (engine->drag.held && (!engine->drag.hovering || !press->active || engine->focus.hover_row != press->place.row)) {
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

void input_tick(JuiEngine *engine) {
    engine->wake_at = 0;
    bar_tick(engine);
    const JuiDrag *drag = &engine->drag;
    if (hover_waits(drag) && drag->hover_due != 0 && engine->clock >= drag->hover_due && !engine->tree_unsettled) {
        hover(engine, drag->mouse);
    }
}

static void move(JuiEngine *engine, const PointerInput *pointer) {
    press_drag(engine, pointer);
    bool taken = capture_move(engine, pointer->point) || bar_move(engine, pointer) || select_drag(engine, pointer->point) || pan_move(engine, pointer->point);
    bool scrolled = !taken && scroll_move(engine, pointer->point, pointer->time);
    if (scrolled) {
        hover_clear(engine);
    } else if (!taken) {
        free_hover(engine, pointer->point);
        press_hold(engine, pointer->point, pointer->time);
    }
    engine->press.armed = engine->press.armed && !taken && !scrolled;
}

static bool catches(JuiEngine *engine, const PointerInput *pointer) {
    const JuiDrag *drag = &engine->drag;
    const JuiScroll *moving = jui_engine_gliding(engine) ? scroll_of_place(&engine->frame, drag->place) : 0;
    scroll_press(engine, pointer->point, pointer->time, (pointer->buttons & records_button_touch) != 0);
    return moving && drag->pressed && scroll_of_place(&engine->frame, drag->place) == moving;
}

static void finger_takes_hover(JuiEngine *engine) {
    if (engine->focus.finger) {
        hover_clear(engine);
        engine->drag.mouse_known = false;
    }
}

static void press_page(JuiEngine *engine, const PointerInput *pointer) {
    bool caught = catches(engine, pointer) && engine->focus.finger;
    engine->drag.dragging = caught && !engine->drag.bar_hold;
    engine->drag.undecided = engine->drag.undecided && !caught;
    pan_press(engine, pointer->point);
    press_begin(engine, pointer);
    engine->press.armed = engine->press.armed && !caught;
    if (capture_press(engine, pointer->point)) {
        engine->drag.pressed = false;
    }
}

static void pointer_down(JuiEngine *engine, const PointerInput *pointer) {
    engine->drag.held = true;
    engine->focus.finger = (pointer->buttons & records_button_touch) != 0;
    engine->drag.mouse_known = engine->drag.mouse_known && engine->drag.mouse == pointer->point;
    engine->drag.mouse = pointer->point;
    finger_takes_hover(engine);
    if (bar_press(engine, pointer)) {
        engine->focus.keyboard = jui_focus_pointed;
        return;
    }
    press_page(engine, pointer);
}

static void tap_through_bar(JuiEngine *engine, const PointerInput *pointer) {
    bool still = pointer->phase == jui_pointer_up && select_near(pointer->point, engine->drag.mouse);
    if (still && bar_tapped(engine, pointer->time)) {
        press_page(engine, pointer);
    }
}

static void hover_after(JuiEngine *engine, SdkPoint point, bool hovered) {
    bool desktop = engine->preferences_record.scroll == records_scroll_desktop;
    if (!engine->focus.finger && !jui_engine_gliding(engine) && (hovered || desktop)) {
        hover(engine, point);
    }
}

static void pointer_up(JuiEngine *engine, const PointerInput *pointer) {
    engine->drag.held = false;
    engine->drag.mouse = pointer->point;
    engine->drag.hover_again = engine->drag.hover_again || engine->press.captured || engine->drag.pan.active;
    engine->drag.hover_due = 0;
    capture_release(engine);
    pan_release(engine);
    if (bar_release(engine)) {
        engine->drag.bar = parts_nowhere;
        hover_after(engine, pointer->point, false);
        return;
    }
    bool dragged = scroll_release(engine, pointer->time);
    engine->press.active = engine->press.active && !dragged;
    if (dragged) {
        hover_after(engine, pointer->point, engine->drag.hovering);
    }
    press_end(engine, pointer);
}

static void time_press(JuiEngine *engine, const PointerInput *pointer) {
    bool lifts = pointer->phase == jui_pointer_up;
    if (lifts || (pointer->phase == jui_pointer_move && select_near(pointer->point, engine->drag.mouse))) {
        press_hold(engine, pointer->point, pointer->time);
    }
    if (lifts) {
        press_lifted(engine, pointer);
    }
    engine->press.armed = engine->press.armed && pointer->phase == jui_pointer_move;
    engine->drag.undecided = engine->drag.undecided && pointer->phase == jui_pointer_move;
}

void input_pointer(JuiEngine *engine, const PointerInput *pointer) {
    jui_frame_enter(engine);
    tap_through_bar(engine, pointer);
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

static void reveal_moved(JuiEngine *engine, uint32_t from) {
    uint32_t target = parts_focused_target(engine);
    if (target != jui_row_none && engine->frame.targets[target].node != from) {
        scroll_reveal(engine, target);
    }
}

static void key_to(JuiEngine *engine, uint32_t key) {
    uint32_t from = parts_focused_node(engine);
    from = from == jui_row_none && key == sdk_key_escape ? escape_from(engine) : from;
    if (jui_frame_editor_at(engine, from) && jui_frame_editor_key(engine, key)) {
        engine->focus.caret_reveal = jui_reveal_field;
    } else if (parts_bubble(engine, from, sdk_event_key, key) != 0) {
        reveal_moved(engine, from);
    } else if (!rows_key(engine, key, from) && !history_key(engine, key, from)) {
        scroll_key(engine, paging_key(engine, key, from));
    }
}

static bool chooses_first(JuiEngine *engine, uint32_t key) {
    bool acts = key == sdk_key_enter || key == sdk_key_space;
    uint32_t first = parts_focused_target(engine);
    if (acts || first == jui_row_none) {
        return acts;
    }
    engine->focus.keyboard = jui_focus_shown;
    scroll_reveal(engine, first);
    if (key == sdk_key_back_tab) {
        engine->focus.row = jui_row_none;
        engine->focus.order = 0;
    }
    return key == sdk_key_tab || key == sdk_key_down;
}

static void key_first(JuiEngine *engine, uint32_t key) {
    uint8_t after = engine->focus.keyboard;
    engine->focus.keyboard = jui_focus_unseen;
    key_to(engine, key);
    if (engine->focus.keyboard == jui_focus_unseen) {
        engine->focus.keyboard = after;
    }
}

void input_key(JuiEngine *engine, uint32_t key) {
    jui_frame_enter(engine);
    bool unchosen = jui_frame_unchosen(engine) && key != sdk_key_escape;
    if (unchosen && chooses_first(engine, key)) {
        return;
    }
    bool alone = unchosen && engine->focus.keyboard == jui_focus_opened;
    engine->focus.keyboard = alone ? jui_focus_opened : jui_focus_shown;
    engine->focus.hover_at = sdk_hover_none;
    engine->drag.told = 0;
    if (key == sdk_key_tab || key == sdk_key_back_tab) {
        tab_move(engine, key == sdk_key_back_tab);
    } else if (unchosen) {
        key_first(engine, key);
    } else if (!parts_activates_nothing(engine, key)) {
        key_to(engine, key);
    }
}

__attribute__((minsize)) void input_focus_target(JuiEngine *engine, uint32_t index) {
    if (index < engine->frame.target_count) {
        input_focus_on(engine, &engine->frame.targets[index]);
    }
}

__attribute__((minsize)) void input_focus_shown(JuiEngine *engine, uint32_t index) {
    input_focus_target(engine, index);
    engine->focus.select_all = true;
    scroll_reveal(engine, index);
}
