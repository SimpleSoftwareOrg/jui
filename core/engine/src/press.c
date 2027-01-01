#include "core/frame/motion.h"
#include "core/frame/panels.h"
#include "press.h"
#include "rt/conv.h"
#include "shown.h"

enum {
    right_button = 2
};

static bool reaches(const JuiFrame *frame, uint32_t node, JuiRect rect, SdkPoint point) {
    SdkPoint inner = point;
    return jui_frame_content_point(frame, node, point, &inner) && parts_inside(rect, inner);
}

static JuiPress press_of(const PointerInput *pointer) {
    bool finger = (pointer->buttons & records_button_touch) != 0;
    return (JuiPress){.down = pointer->time, .place = parts_nowhere, .point = pointer->point, .armed = true, .unseen = true, .finger = finger};
}

__attribute__((noinline, minsize)) static uint32_t part_at(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    return target != 0 ? parts_event(engine, target->node, sdk_event_part, input_relative(&engine->frame, target, point)) : 0;
}

static bool context_press(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    return parts_bubble(engine, target->node, sdk_event_context, input_relative(&engine->frame, target, point)) != 0;
}

static void effect_on_target(JuiEngine *engine, const JuiTarget *target, SdkPoint within) {
    const JuiPressEffect *effect = &engine->effect;
    bool same = (effect->flags & jui_effect_held) != 0 && effect->place.row == target->row && effect->place.item == target->item;
    if (!engine->press.active) {
        engine->effect.flags = 0;
    } else if (!same) {
        jui_effect_start(engine, engine->press.place, within, true);
    }
}

static uint32_t kept_anchor(const JuiEngine *engine, const JuiTarget *target) {
    const JuiFrame *frame = &engine->frame;
    uint32_t focused = parts_focused_target(engine);
    bool same = focused != jui_row_none && frame->parent[frame->targets[focused].node] == frame->parent[target->node];
    return same ? engine->focus.anchor : jui_row_none;
}

__attribute__((minsize)) static void press_target(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    uint32_t kept = kept_anchor(engine, target);
    input_focus_on(engine, target);
    uint32_t anchor = engine->focus.anchor;
    if ((pointer->buttons & right_button) != 0) {
        bool opened = context_press(engine, target, pointer->point);
        (void)opened;
        engine->press.armed = false;
        return;
    }
    engine->focus.caret_reveal = jui_reveal_caret;
    engine->press.active = true;
    SdkPoint within = input_relative(&engine->frame, target, pointer->point);
    bool used = parts_bubble(engine, target->node, sdk_event_press, within) != 0;
    if (!collection_press(engine, target, kept) && !used) {
        engine->press.active = false;
    }
    effect_on_target(engine, target, within);
    select_press(engine, target, pointer, anchor);
}

__attribute__((minsize)) static void press_on(JuiEngine *engine, const JuiTarget *target, uint32_t panel, const PointerInput *pointer) {
    engine->focus.keyboard = jui_focus_pointed;
    engine->focus.muted = false;
    if (overlays_dismiss_outside(engine, target != 0 ? target->node : panel)) {
        return;
    }
    if (target != 0) {
        press_target(engine, target, pointer);
    } else if (panel == jui_row_none) {
        engine->focus.row = jui_row_none;
        engine->focus.order = 0;
    }
}

static const JuiTarget *held_target(const JuiFrame *frame, const JuiPress *held, SdkPoint *point) {
    uint32_t first = parts_target_of(frame, held->place.row, held->place.item);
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

static void hold_as_shown(JuiEngine *engine, const JuiShownTarget *seen) {
    JuiPress *press = &engine->press;
    if (seen->row == jui_shown_ground) {
        return;
    }
    press->origin = seen->origin;
    press->place = (JuiPlace){seen->row, seen->item};
    SdkPoint point = press->point;
    const JuiTarget *target = held_target(&engine->frame, press, &point);
    bool one = seen->part != 0 && (target == 0 || parts_word(engine, target->node, false) == 0);
    press->part = one ? seen->part : part_at(engine, target, point);
}

__attribute__((noinline, minsize)) static const JuiTarget *target_at(const JuiEngine *engine, SdkPoint point) {
    uint32_t index = jui_engine_target_at(engine, point);
    return index != jui_row_none ? &engine->frame.targets[index] : 0;
}

static JuiShownTarget seen_of(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    JuiShownTarget seen = {.row = jui_shown_ground};
    if (target != 0) {
        seen.row = conv_low_u16(target->row);
        seen.item = target->item;
        seen.part = part_at(engine, target, point);
        seen.origin = jui_frame_origin(&engine->frame, target->node);
    }
    return seen;
}

__attribute__((noinline, minsize)) static void refuse_unseen(JuiEngine *engine) {
    const JuiTarget *target = target_at(engine, engine->press.point);
    if (target != 0 && engine->meant.parts != jui_act_never) {
        engine->meant.told = (JuiPlace){target->row, target->item};
        engine->meant.told_at = engine->press.down;
    }
    engine->press.armed = false;
    jui_frame_say(engine, jui_row_none, jui_said_changed);
}

__attribute__((noinline)) static bool as_seen(JuiEngine *engine, const JuiPress *press, const JuiTarget *target) {
    JuiShownTarget now = seen_of(engine, target, press->point);
    bool same = target == 0 ? press->place.row == jui_row_none : press->place.row == target->row && press->place.item == target->item;
    engine->press.origin = now.origin;
    return same && press->part == now.part;
}

static void press_mouse(JuiEngine *engine, const JuiShownTarget *seen, const PointerInput *pointer) {
    if (engine->data_unsettled) {
        frame_now(engine);
        engine->input_unsettled = true;
    }
    hold_as_shown(engine, seen);
    shown_expect(engine, engine->press.place.row, engine->press.place.item, pointer->time);
    const JuiTarget *target = target_at(engine, pointer->point);
    engine->meant.unseen |= target != 0 && parts_moved(engine, target->node, false);
    if (!engine->meant.unseen && as_seen(engine, &engine->press, target)) {
        press_on(engine, target, target != 0 ? jui_row_none : input_panel_at(&engine->frame, pointer->point, jui_row_none), pointer);
    } else {
        refuse_unseen(engine);
    }
}

static bool strikes_another(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    const JuiPress *last = &engine->acted;
    bool again = last->active && pointer->time < last->down + jui_meant_again_us && select_same_place(pointer->point, last->point);
    return again && !as_seen(engine, last, target) && !as_seen(engine, last, target_at(engine, last->point));
}

static void effect_finger(JuiEngine *engine) {
    SdkPoint point = engine->press.point;
    const JuiTarget *held = held_target(&engine->frame, &engine->press, &point);
    if (engine->press.armed && !engine->meant.unseen && held != 0) {
        jui_effect_start(engine, engine->press.place, input_relative(&engine->frame, held, point), true);
    }
}

__attribute__((minsize)) static uint32_t held_panel(const JuiFrame *frame, const JuiPress *press, bool *gone) {
    uint32_t row = (uint32_t)press->origin.across;
    if (row == 0) {
        return jui_row_none;
    }
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        uint32_t caller = frame->overlays[i].caller;
        if (jui_frame_stands_raw(frame, caller, row - 1, (uint32_t)press->origin.down)) {
            return caller;
        }
    }
    *gone = true;
    return jui_row_none;
}

static void press_finger(JuiEngine *engine, const JuiShownTarget *seen, const PointerInput *pointer) {
    hold_as_shown(engine, seen);
    JuiPress *press = &engine->press;
    shown_expect(engine, press->place.row, press->place.item, pointer->time);
    if (press->place.row == jui_row_none) {
        uint32_t panel = input_panel_at(&engine->frame, pointer->point, jui_row_none);
        press->origin = panel != jui_row_none
            ? (JuiShift){(int32_t)(engine->frame.row[panel] + 1), (int32_t)engine->frame.item[panel]}
            : (JuiShift){0, (int32_t)engine->open_sequence};
        return;
    }
    SdkPoint point = press->point;
    const JuiTarget *target = held_target(&engine->frame, press, &point);
    engine->meant.unseen |= target != 0 && parts_moved(engine, target->node, false);
    effect_finger(engine);
}

static void press_judged(JuiEngine *engine, const JuiShownTarget *seen, const PointerInput *pointer) {
    if (engine->press.finger) {
        press_finger(engine, seen, pointer);
    } else if (engine->press.armed) {
        press_mouse(engine, seen, pointer);
    } else {
        shown_expect(engine, engine->press.place.row, engine->press.place.item, pointer->time);
    }
}

void press_begin(JuiEngine *engine, const PointerInput *pointer) {
    if (engine->frame.nodes == 0) {
        return;
    }
    shown_replaced(engine, jui_row_none);
    const JuiTarget *target = target_at(engine, pointer->point);
    JuiShownTarget seen = seen_of(engine, target, pointer->point);
    engine->drag.told = 0;
    bool other = strikes_another(engine, target, pointer);
    shown_find(engine, pointer->point, pointer->time, &seen);
    engine->press = press_of(pointer);
    bool replaced = seen.row == jui_shown_ground && seen.item == shown_deleted;
    engine->press.armed = !engine->drag.thumb && !replaced && (!other || target != 0);
    engine->meant.unseen = other || (seen.row == jui_shown_ground && (target != 0 || replaced));
    press_judged(engine, &seen, pointer);
}

static void act_held(JuiEngine *engine, const JuiTarget *target, uint32_t panel, const PointerInput *pointer) {
    if (target == 0 && engine->press.origin.across == 0 && (uint32_t)engine->press.origin.down != engine->open_sequence) {
        return;
    }
    press_on(engine, target, panel, pointer);
}

static void press_held(JuiEngine *engine, uint64_t time) {
    const JuiPress *press = &engine->press;
    SdkPoint point = press->point;
    const JuiTarget *target = held_target(&engine->frame, press, &point);
    bool gone = target == 0 && press->place.row != jui_row_none;
    uint32_t panel = target == 0 && !gone ? held_panel(&engine->frame, press, &gone) : jui_row_none;
    if (press->armed && press->finger && !(gone && press->turned)) {
        PointerInput pointer = {jui_pointer_down, point, 0, time, 0, 0};
        if (gone || engine->meant.unseen) {
            refuse_unseen(engine);
            return;
        }
        act_held(engine, target, panel, &pointer);
    }
}

void press_lifted(JuiEngine *engine, const PointerInput *pointer) {
    shown_replaced(engine, jui_row_none);
    if (!select_near(engine->press.point, pointer->point) && part_at(engine, target_at(engine, pointer->point), pointer->point) != engine->press.part) {
        engine->press.armed = false;
        parts_cancel_press(engine);
    }
    press_held(engine, pointer->time);
}

static void hold_unseen(JuiEngine *engine) {
    JuiPress *press = &engine->press;
    if (press->unseen && press->active) {
        press->unseen = false;
        press->held = true;
        press->drawn = false;
    }
}

void input_press_frame(JuiEngine *engine) {
    JuiPress *press = &engine->press;
    press->unseen = false;
    if (press->held && press->drawn) {
        press->held = false;
    } else if (press->held) {
        press->drawn = true;
        engine->wake_at = engine->clock + 1;
    }
}

static uint32_t let_go(JuiEngine *engine) {
    JuiPress *press = &engine->press;
    bool active = press->active;
    press->active = false;
    return active ? parts_target_of(&engine->frame, press->place.row, press->place.item) : jui_row_none;
}

static const JuiTarget *lifted_from(const JuiFrame *frame, uint32_t index, SdkPoint point) {
    uint32_t under = input_target_of_at(frame, point, &frame->targets[index]);
    return &frame->targets[under != jui_row_none ? under : index];
}

static uint32_t lift_of(const JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer) {
    const JuiPress *held = &engine->press;
    bool stays = held->finger && pointer->time < held->down + jui_long_press_us && select_near(held->point, pointer->point);
    bool inside = stays || reaches(&engine->frame, target->node, target->rect, pointer->point);
    return inside ? input_relative(&engine->frame, target, pointer->point) | 1 : 0;
}

static bool release(JuiEngine *engine, uint32_t index, const PointerInput *pointer) {
    if (index == jui_row_none) {
        return false;
    }
    const JuiTarget *target = lifted_from(&engine->frame, index, pointer->point);
    uint32_t lift = lift_of(engine, target, pointer);
    uint32_t handled = parts_event(engine, target->node, sdk_event_release, lift);
    if (handled == 0 && lift != 0 && jui_frame_opening(&engine->frame, target->node)) {
        handled = parts_bubble(engine, engine->frame.parent[target->node], sdk_event_release, 1);
    }
    if (lift != 0) {
        engine->acted = engine->press;
        engine->acted.down = pointer->time;
        engine->acted.active = true;
        collection_release(engine, target, pointer->modifiers);
    }
    return lift != 0;
}

static bool cancel_unseen(JuiEngine *engine, SdkPoint point) {
    if (!engine->press.active || !engine->meant.unseen) {
        return false;
    }
    parts_cancel_press(engine);
    if (select_near(engine->press.point, point)) {
        refuse_unseen(engine);
    }
    return true;
}

__attribute__((minsize)) void press_end(JuiEngine *engine, const PointerInput *pointer) {
    engine->focus.selecting = false;
    hold_unseen(engine);
    if (cancel_unseen(engine, pointer->point)) {
        return;
    }
    bool clicks = engine->press.active && !engine->press.finger && !engine->press.turned && select_near(engine->press.point, pointer->point);
    const JuiTarget *now = target_at(engine, pointer->point);
    bool left = now == 0 || now->row != engine->press.place.row || now->item != engine->press.place.item;
    bool counted = release(engine, let_go(engine), pointer);
    jui_effect_end(engine, counted);
    if (!counted && clicks && left) {
        refuse_unseen(engine);
    }
}

__attribute__((noinline, minsize)) void parts_cancel_press(JuiEngine *engine) {
    uint32_t index = let_go(engine);
    jui_effect_end(engine, false);
    if (index != jui_row_none) {
        uint32_t handled = parts_event(engine, engine->frame.targets[index].node, sdk_event_release, 0);
        (void)handled;
    }
}

void input_activate(JuiEngine *engine, uint32_t index, SdkPoint point) {
    const JuiTarget *target = &engine->frame.targets[index];
    PointerInput tap = {.phase = jui_pointer_down, .point = point, .time = engine->clock};
    (void)overlays_dismiss_outside(engine, target->node);
    JuiShownTarget seen = seen_of(engine, target, point);
    engine->press = press_of(&tap);
    engine->meant.unseen = false;
    hold_as_shown(engine, &seen);
    press_target(engine, target, &tap);
    if ((engine->effect.flags & jui_effect_held) != 0) {
        engine->effect.point = UINT32_MAX;
    }
    shown_expect(engine, target->row, target->item, engine->clock);
    engine->press.armed = false;
    engine->press.unseen = false;
    press_end(engine, &tap);
}

static bool rests(const JuiEngine *engine, SdkPoint point) {
    const JuiPress *held = &engine->press;
    uint32_t index = held->finger ? input_target_of_at(&engine->frame, point, 0) : jui_row_none;
    const JuiTarget *target = index != jui_row_none ? &engine->frame.targets[index] : 0;
    bool inside = target != 0 && target->row == held->place.row && target->item == held->place.item && !parts_edits_text(&engine->frame, target->node);
    return inside || select_near(point, engine->drag.mouse);
}

__attribute__((minsize)) static void hold_on(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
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

static bool finger_left(JuiEngine *engine, SdkPoint point) {
    const JuiPress *held = &engine->press;
    if (!held->active || !held->finger || held->captured || select_near(held->point, point)) {
        return false;
    }
    uint32_t from = parts_target_of(&engine->frame, held->place.row, held->place.item);
    if (from != jui_row_none && parts_edits_text(&engine->frame, engine->frame.targets[from].node)) {
        return false;
    }
    const JuiTarget *now = target_at(engine, point);
    bool same = now != 0 && now->row == held->place.row && now->item == held->place.item;
    return !same || part_at(engine, now, point) != held->part;
}

void press_hold(JuiEngine *engine, SdkPoint point, uint64_t time) {
    JuiPress *held = &engine->press;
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
    if (finger_left(engine, point)) {
        parts_cancel_press(engine);
    }
}

void press_drag(JuiEngine *engine, const PointerInput *pointer) {
    const JuiPress *held = &engine->press;
    SdkPoint point = held->point;
    bool waits = held->armed && engine->drag.undecided && pan_sideways(&engine->drag, pointer->point);
    if (waits && held_target(&engine->frame, held, &point) != 0 && capture_at(&engine->frame, point)) {
        press_held(engine, pointer->time);
        (void)give_to_area(engine, point);
    }
}
