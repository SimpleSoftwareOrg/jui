#include "core/frame/panels.h"
#include "press.h"
#include "shown.h"

enum {
    right_button = 2
};

static bool reaches(const JuiFrame *frame, uint32_t node, JuiRect rect, SdkPoint point) {
    SdkPoint inner = point;
    return jui_frame_content_point(frame, node, point, &inner) && parts_inside(rect, inner);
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
    return target != 0 ? parts_event(engine, target->node, sdk_event_part, input_relative(&engine->frame, target, point)) : 0;
}

static bool context_press(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    return parts_bubble(engine, target->node, sdk_event_context, input_relative(&engine->frame, target, point)) != 0;
}

static void press_target(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    uint32_t kept = engine->focus.row == target->row ? engine->focus.anchor : jui_row_none;
    input_focus_on(engine, target);
    uint32_t anchor = engine->focus.anchor;
    if ((pointer->buttons & right_button) != 0) {
        bool opened = context_press(engine, target, pointer->point);
        (void)opened;
        return;
    }
    engine->focus.pressed_row = target->row;
    engine->focus.caret_reveal = jui_reveal_caret;
    arm_long_press(engine, target, pointer);
    bool used = parts_bubble(engine, target->node, sdk_event_press, input_relative(&engine->frame, target, pointer->point)) != 0;
    if (!collection_press(engine, target, kept) && !used) {
        engine->focus.pressed_row = jui_row_none;
    }
    select_press(engine, target, pointer, anchor);
}

static void press_on(JuiEngine *engine, const JuiTarget *target, uint32_t panel, const PointerInput *pointer) {
    engine->focus.keyboard = jui_focus_pointed;
    engine->focus.muted = false;
    overlays_dismiss_outside(engine, target != 0 ? target->node : panel);
    if (target != 0) {
        press_target(engine, target, pointer);
    } else if (panel == jui_row_none) {
        engine->focus.row = jui_row_none;
        engine->focus.order = 0;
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
    uint32_t index = input_target_of_at(frame, *point, &frame->targets[first]);
    return index != jui_row_none && input_panel_at(frame, *point, index) == jui_row_none ? &frame->targets[index] : 0;
}

static SdkPoint press_settled(JuiEngine *engine, const JuiTarget *target, uint32_t panel, const PointerInput *pointer) {
    JuiLongPress held = held_on(engine, target, pointer);
    PointerInput moved = *pointer;
    frame_now(engine);
    engine->input_unsettled = true;
    const JuiTarget *now = held_target(&engine->frame, &held, &moved.point);
    uint32_t around = now != 0 ? jui_row_none : input_panel_at(&engine->frame, pointer->point, jui_row_none);
    bool gone = now == 0 && (held.row != jui_row_none || (panel != jui_row_none && around == jui_row_none));
    if (!gone) {
        press_on(engine, now, around, &moved);
    }
    return moved.point;
}

static JuiLongPress held_as_shown(JuiEngine *engine, const JuiShownTarget *seen, const PointerInput *pointer) {
    JuiLongPress held = {pointer->time, pointer->point, seen->origin, seen->row, seen->item, seen->part, true, true};
    SdkPoint point = pointer->point;
    const JuiTarget *target = held_target(&engine->frame, &held, &point);
    held.part = seen->part != 0 ? seen->part : part_at(engine, target, point);
    return held;
}

static void arm_finger(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    JuiShownTarget seen = {.row = jui_shown_ground};
    ShownFound found = shown_find(engine, pointer->point, pointer->time, &seen);
    arm_long_press(engine, found == shown_unknown ? target : 0, pointer);
    if (found == shown_target) {
        engine->long_press = held_as_shown(engine, &seen, pointer);
    }
    engine->long_press.finger = true;
    engine->meant.unseen = found == shown_nothing && (target != 0 || seen.item == shown_deleted);
}

SdkPoint press_begin(JuiEngine *engine, const PointerInput *pointer) {
    if (engine->frame.nodes == 0) {
        return pointer->point;
    }
    uint32_t index = input_target_of_at(&engine->frame, pointer->point, 0);
    uint32_t panel = input_panel_at(&engine->frame, pointer->point, index);
    const JuiTarget *target = index != jui_row_none && panel == jui_row_none ? &engine->frame.targets[index] : 0;
    engine->long_press.part = part_at(engine, target, pointer->point);
    SdkPoint pressed = pointer->point;
    if ((pointer->buttons & records_button_touch) != 0) {
        arm_finger(engine, target, pointer);
    } else if (engine->data_unsettled) {
        pressed = press_settled(engine, target, panel, pointer);
    } else {
        press_on(engine, target, panel, pointer);
    }
    shown_expect(engine, engine->long_press.row, engine->long_press.item, pointer->time);
    return pressed;
}

static void refuse_unseen(JuiEngine *engine, const JuiLongPress *held) {
    uint32_t index = input_target_of_at(&engine->frame, held->point, 0);
    if (index != jui_row_none) {
        const JuiTarget *target = &engine->frame.targets[index];
        engine->meant.told = (JuiPlace){target->row, target->item};
        engine->meant.told_at = held->down;
    }
    jui_frame_say(engine, jui_row_none, jui_said_changed);
}

void press_held(JuiEngine *engine, uint64_t time) {
    JuiLongPress held = engine->long_press;
    SdkPoint point = held.point;
    const JuiTarget *target = held_target(&engine->frame, &held, &point);
    bool gone = target == 0 && held.row != jui_row_none;
    if (held.armed && held.finger && !gone) {
        PointerInput pointer = {jui_pointer_down, point, 0, time, 0, 0};
        bool unseen = engine->press_shown.unseen;
        if (engine->meant.unseen) {
            refuse_unseen(engine, &held);
            return;
        }
        press_on(engine, target, target != 0 ? jui_row_none : input_panel_at(&engine->frame, pointer.point, jui_row_none), &pointer);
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

void press_end(JuiEngine *engine, const PointerInput *pointer) {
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
        if (handled == 0 && inside && jui_frame_opening(&engine->frame, target->node)) {
            handled = parts_bubble(engine, engine->frame.parent[target->node], sdk_event_release, 1);
        }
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
    shown_expect(engine, target->row, target->item, engine->clock);
    engine->long_press.armed = false;
    engine->press_shown.unseen = false;
    press_end(engine, &tap);
}

static bool rests(const JuiEngine *engine, SdkPoint point) {
    const JuiLongPress *held = &engine->long_press;
    uint32_t index = held->finger ? input_target_of_at(&engine->frame, point, 0) : jui_row_none;
    const JuiTarget *target = index != jui_row_none ? &engine->frame.targets[index] : 0;
    bool inside = target != 0 && target->row == held->row && target->item == held->item && !parts_edits_text(&engine->frame, target->node);
    return inside || select_near(point, engine->drag.mouse);
}

static void hold_on(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    SdkPoint within = input_relative(&engine->frame, target, point);
    if (!select_hold(engine, target, point) && (collection_hold(engine, target) || parts_context_held(engine, target, within))) {
        parts_cancel_press(engine);
    }
}

static bool give_to_area(JuiEngine *engine, SdkPoint point) {
    JuiDrag *drag = &engine->drag;
    bool taken = drag->undecided && capture_press(engine, point);
    drag->undecided = drag->undecided && !taken;
    drag->pressed = drag->pressed && !taken;
    return taken;
}

static void focus_held(JuiEngine *engine, uint64_t time) {
    JuiFocus before = engine->focus;
    press_held(engine, time);
    uint32_t index = parts_focused_target(engine);
    bool moved = engine->focus.row != before.row || engine->focus.item != before.item;
    if (moved && index != jui_row_none && parts_edits_text(&engine->frame, engine->frame.targets[index].node)) {
        frame_now(engine);
    }
}

void press_hold(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiLongPress *held = &engine->long_press;
    held->armed = held->armed && rests(engine, point);
    if (held->armed && time >= held->down + jui_long_press_us) {
        focus_held(engine, time);
        SdkPoint pressed = held->point;
        const JuiTarget *target = held_target(&engine->frame, held, &pressed);
        held->armed = false;
        if (target != 0 && !give_to_area(engine, pressed)) {
            hold_on(engine, target, pressed);
        }
    }
}

void press_drag(JuiEngine *engine, const PointerInput *pointer) {
    const JuiLongPress *held = &engine->long_press;
    SdkPoint point = held->point;
    bool waits = held->armed && engine->drag.undecided && pan_sideways(&engine->drag, pointer->point);
    if (waits && held_target(&engine->frame, held, &point) != 0 && capture_at(&engine->frame, point)) {
        press_held(engine, pointer->time);
        (void)give_to_area(engine, point);
    }
}
