#include "parts.h"

void press_begin(JuiEngine *engine, const JuiTarget *target, SdkPoint origin, uint64_t time) {
    engine->focus.pressed_row = target->row;
    engine->press_shown.unseen = true;
    uint64_t now = engine->clock;
    engine->focus.press = (JuiPress){true, true, false, false, target->row, target->item, origin, now, now, time > now, false};
}

void press_hold_unseen(JuiEngine *engine) {
    JuiPressShown *shown = &engine->press_shown;
    if (shown->unseen && engine->focus.pressed_row != jui_row_none) {
        JuiPressShown held = {engine->focus.pressed_row, engine->focus.item, false, true, false};
        *shown = held;
    }
}

static void press_stamp(JuiEngine *engine) {
    JuiPress *press = &engine->focus.press;
    if (press->down_waits && engine->clock > press->down_at) {
        press->up_at = press->up_at == press->down_at ? engine->clock : press->up_at;
        press->down_at = engine->clock;
        press->down_waits = false;
    }
    if (press->up_waits && engine->clock > press->up_at) {
        press->up_at = engine->clock;
        press->up_waits = false;
    }
}

void input_press_frame(JuiEngine *engine) {
    JuiPressShown *shown = &engine->press_shown;
    press_stamp(engine);
    shown->unseen = false;
    if (shown->held && shown->drawn) {
        shown->held = false;
    } else if (shown->held) {
        shown->drawn = true;
        engine->wake_at = engine->clock + 1;
    }
}

void press_let_go(JuiEngine *engine, bool clicked, uint64_t time) {
    JuiPress *press = &engine->focus.press;
    if (press->held) {
        press->clicked = clicked;
        press->up_at = engine->clock;
        press->up_waits = time > engine->clock;
        press->held = false;
    }
}
