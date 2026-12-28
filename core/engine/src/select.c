#include "parts.h"

enum {
    finger_width = 24
};

__attribute__((noinline)) static bool within(SdkPoint first, SdkPoint second, uint32_t room) {
    uint32_t across = sdk_left(first) > sdk_left(second) ? sdk_left(first) - sdk_left(second) : sdk_left(second) - sdk_left(first);
    uint32_t down = sdk_top(first) > sdk_top(second) ? sdk_top(first) - sdk_top(second) : sdk_top(second) - sdk_top(first);
    return across <= room && down <= room;
}

bool select_near(SdkPoint first, SdkPoint second) {
    return within(first, second, jui_scroll_slop);
}

bool select_same_place(SdkPoint first, SdkPoint second) {
    return within(first, second, finger_width);
}

static uint32_t count_click(JuiFocus *focus, const JuiTarget *target, const PointerInput *pointer) {
    bool soon = pointer->time >= focus->click_time && pointer->time - focus->click_time <= jui_click_us;
    bool again = focus->click_row == target->row && soon && select_near(focus->click_point, pointer->point);
    focus->clicks = again && focus->clicks < jui_click_limit ? focus->clicks + 1 : 1;
    focus->click_time = pointer->time;
    focus->click_point = pointer->point;
    focus->click_row = target->row;
    return focus->clicks;
}

static void pick_clicked(JuiEngine *engine, SdkPoint point) {
    jui_frame_editor_pick(engine, point, engine->focus.clicks == jui_click_limit ? jui_pick_all : jui_pick_word);
}

void select_press(JuiEngine *engine, const JuiTarget *target, const PointerInput *pointer, uint32_t anchor) {
    uint32_t clicks = count_click(&engine->focus, target, pointer);
    if (!jui_frame_editor_at(engine, target->node)) {
        return;
    }
    engine->focus.selecting = true;
    if ((pointer->modifiers & records_modifier_shift) != 0) {
        engine->focus.anchor = anchor;
        engine->focus.clicks = 1;
        jui_frame_editor_pick(engine, pointer->point, jui_pick_extend);
    } else if (clicks > 1) {
        pick_clicked(engine, pointer->point);
    }
}

static bool on_editor(const JuiEngine *engine) {
    return engine->focus.selecting && engine->press.active && engine->press.place.row == engine->focus.row;
}

bool select_drag(JuiEngine *engine, SdkPoint point) {
    if (!on_editor(engine)) {
        engine->focus.selecting = false;
        return false;
    }
    const JuiPress *held = &engine->press;
    if (held->armed && engine->drag.mouse == point) {
        return false;
    }
    bool near = select_near(held->point, point);
    if (near && !held->finger && engine->focus.clicks > 1) {
        pick_clicked(engine, held->point);
    } else if (!held->finger || !near) {
        jui_frame_editor_pick(engine, point, jui_pick_extend);
    }
    return true;
}

bool select_hold(JuiEngine *engine, const JuiTarget *target, SdkPoint point) {
    if (!jui_frame_editor_at(engine, target->node)) {
        return false;
    }
    engine->focus.selecting = engine->press.finger;
    jui_frame_editor_pick(engine, point, jui_pick_word);
    return true;
}
