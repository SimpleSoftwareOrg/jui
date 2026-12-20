#include "parts.h"

enum {
    halves = 2
};

void input_text(JuiEngine *engine, uint32_t code_point) {
    jui_frame_enter(engine);
    uint32_t index = parts_focused_target(engine);
    if (index != jui_row_none) {
        uint32_t handled = parts_event(engine, engine->frame.targets[index].node, sdk_event_text, code_point);
        (void)handled;
    }
}

void input_context(JuiEngine *engine) {
    jui_frame_enter(engine);
    engine->focus.keyboard = true;
    uint32_t index = parts_focused_target(engine);
    if (index != jui_row_none) {
        const JuiTarget *target = &engine->frame.targets[index];
        SdkPoint middle = sdk_point(sdk_width(target->rect.size) / halves, sdk_height(target->rect.size) / halves);
        uint32_t used = parts_bubble(engine, target->node, sdk_event_context, middle);
        (void)used;
    }
}
