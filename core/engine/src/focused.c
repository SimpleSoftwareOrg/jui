#include <string.h>

#include "parts.h"

enum {
    halves = 2
};

uint32_t parts_target_of(const JuiFrame *frame, uint32_t row, uint32_t item) {
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].row == row && frame->targets[i].item == item) {
            return i;
        }
    }
    return jui_row_none;
}

void parts_focus_reset(JuiFocus *focus) {
    memset(focus, 0, sizeof *focus);
    focus->row = jui_row_none;
    focus->item = jui_row_none;
    focus->list = jui_row_none;
    focus->pressed_row = jui_row_none;
    focus->hover_row = jui_row_none;
    focus->hover_item = jui_row_none;
    focus->hover_at = sdk_hover_none;
}

void parts_drag_reset(JuiDrag *drag) {
    memset(drag, 0, sizeof *drag);
    drag->place = parts_nowhere;
    drag->bar = parts_nowhere;
    drag->moved = parts_nowhere;
}

void parts_page_gone(JuiEngine *engine) {
    JuiDrag before = engine->drag;
    build_reset(&engine->frame);
    engine->frame.ways.drawn = 0;
    overlays_reset(engine);
    parts_focus_reset(&engine->focus);
    memset(&engine->long_press, 0, sizeof engine->long_press);
    memset(&engine->press_shown, 0, sizeof engine->press_shown);
    memset(&engine->capture, 0, sizeof engine->capture);
    parts_drag_reset(&engine->drag);
    engine->drag.held = before.held;
    engine->drag.hovering = before.hovering;
    engine->drag.mouse = before.mouse;
    engine->drag.mouse_known = before.mouse_known;
    engine->drag.hover_again = before.mouse_known;
}

uint32_t parts_focused_target(const JuiEngine *engine) {
    return parts_target_of(&engine->frame, engine->focus.row, engine->focus.item);
}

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
    engine->focus.keyboard = jui_focus_shown;
    uint32_t index = parts_focused_target(engine);
    if (index != jui_row_none) {
        const JuiTarget *target = &engine->frame.targets[index];
        SdkPoint middle = sdk_point(sdk_width(target->rect.size) / halves, sdk_height(target->rect.size) / halves);
        uint32_t used = parts_bubble(engine, target->node, sdk_event_context, middle);
        (void)used;
    }
}

uint32_t parts_focused_node(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t index = parts_focused_target(engine);
    if (index != jui_row_none) {
        return frame->targets[index].node;
    }
    for (uint32_t node = 0; node < frame->nodes; node++) {
        bool same = frame->row[node] == engine->focus.row && frame->item[node] == engine->focus.item && !jui_frame_hidden(frame, node);
        if (same && jui_frame_unavailable(frame, node)) {
            return node;
        }
    }
    return jui_row_none;
}

bool parts_activates_nothing(const JuiEngine *engine, uint32_t key) {
    bool activates = key == sdk_key_enter || key == sdk_key_space;
    return activates && parts_focused_target(engine) == jui_row_none && parts_focused_node(engine) != jui_row_none;
}

bool parts_context_held(JuiEngine *engine, const JuiTarget *target, SdkPoint within) {
    uint32_t row = engine->focus.hover_row;
    uint32_t item = engine->focus.hover_item;
    if (!engine->long_press.finger) {
        engine->focus.hover_row = target->row;
        engine->focus.hover_item = target->item;
    }
    bool taken = parts_bubble(engine, target->node, sdk_event_context, within) != 0;
    engine->focus.hover_row = row;
    engine->focus.hover_item = item;
    return taken;
}
