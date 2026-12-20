#include "parts.h"

void press_begin(JuiEngine *engine, uint32_t row, uint32_t item, SdkPoint origin) {
    engine->focus.pressed_row = row;
    engine->press_shown.unseen = true;
    engine->focus.press = (JuiPress){true, true, false, false, row, item, origin, engine->clock, engine->clock};
}

void press_hold_unseen(JuiEngine *engine) {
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

void press_let_go(JuiEngine *engine, bool clicked) {
    JuiPress *press = &engine->focus.press;
    if (press->held) {
        press->clicked = clicked;
        press->up_at = engine->clock;
        press->held = false;
    }
}
