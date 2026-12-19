#include "pass.h"

static bool pressable(uint32_t role) {
    static const uint32_t roles[] = {sdk_role_button, sdk_role_checkbox, sdk_role_tab, sdk_role_menuitem, sdk_role_radio, sdk_role_switch, sdk_role_link};
    for (uint32_t i = 0; i < sizeof roles / sizeof roles[0]; i++) {
        if (roles[i] == role) {
            return true;
        }
    }
    return false;
}

static bool pressed_entry(const JuiEngine *engine, const JuiA11y *entry) {
    const JuiFrame *frame = &engine->frame;
    bool held = pass_node(frame, entry->node) && frame->row[entry->node] == engine->focus.pressed_row;
    return held && frame->item[entry->node] == engine->focus.item && pressable(entry->role);
}

static bool shows_press(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool own = draw->node == node || (pass_node(frame, draw->node) && jui_frame_within(frame, draw->node, node));
        bool marked = draw->kind == jui_draw_feedback || (pass_variant(draw) & sdk_variant_pressed) != 0;
        if (own && marked) {
            return true;
        }
    }
    return false;
}

void rule_press(const Pass *pass) {
    const JuiEngine *engine = pass->engine;
    if (engine->focus.pressed_row == jui_row_none) {
        return;
    }
    for (uint32_t i = 0; i < pass->frame->a11y_count; i++) {
        const JuiA11y *entry = &pass->frame->a11y[i];
        if (pressed_entry(engine, entry) && !shows_press(pass->frame, entry->node)) {
            pass_found(pass, invariant_press_feedback, entry->node, entry->role);
        }
    }
}
