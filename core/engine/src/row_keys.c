#include "parts.h"

static bool is_row(const JuiFrame *frame, uint32_t node) {
    return node != jui_row_none && (frame->rows[node] & jui_row_answers) != 0;
}

static const JuiScroll *moving_around(const JuiFrame *frame, uint32_t node) {
    const JuiScroll *scroll = scroll_around(frame, node);
    for (uint32_t depth = 0; scroll != 0 && depth < jui_frame_level_cap; depth++) {
        uint32_t view = scroll->axis == sdk_axis_horizontal ? sdk_width(scroll->rect.size) : sdk_height(scroll->rect.size);
        if (scroll->content > view) {
            break;
        }
        scroll = scroll_outside(frame, scroll);
    }
    return scroll;
}

static bool under(JuiRect first, JuiRect second) {
    return sdk_left(first.point) < sdk_left(second.point) + sdk_width(second.size) &&
           sdk_left(second.point) < sdk_left(first.point) + sdk_width(first.size);
}

static bool joins(const JuiFrame *frame, const JuiTarget *target, const JuiTarget *from) {
    return is_row(frame, target->node) && under(target->rect, from->rect) &&
           jui_frame_owner(frame, target->node) == jui_frame_owner(frame, from->node) &&
           moving_around(frame, target->node) == moving_around(frame, from->node);
}

static bool same_container(const JuiFrame *frame, const JuiTarget *target, uint32_t holder, bool far) {
    return !far || frame->parent[target->node] == holder;
}

static uint32_t row_from(const JuiFrame *frame, uint32_t start, uint32_t key) {
    bool back = key == sdk_key_up || key == sdk_key_home;
    bool far = key == sdk_key_home || key == sdk_key_end;
    const JuiTarget *from = &frame->targets[start];
    uint32_t holder = frame->parent[from->node];
    uint32_t found = jui_row_none;
    for (uint32_t i = back ? start - 1 : start + 1; i < frame->target_count && (far || found == jui_row_none); i = back ? i - 1 : i + 1) {
        bool stays = same_container(frame, &frame->targets[i], holder, far);
        if (joins(frame, &frame->targets[i], from) && stays) {
            found = i;
        }
    }
    return found;
}

bool rows_key(JuiEngine *engine, uint32_t key, uint32_t from) {
    bool moving = key == sdk_key_up || key == sdk_key_down || key == sdk_key_home || key == sdk_key_end;
    if (!moving || engine->input_modifiers != 0 || !is_row(&engine->frame, from)) {
        return false;
    }
    uint32_t start = parts_focused_target(engine);
    uint32_t target = start != jui_row_none ? row_from(&engine->frame, start, key) : jui_row_none;
    if (target == jui_row_none) {
        return false;
    }
    engine->focus.row = engine->frame.targets[target].row;
    engine->focus.item = engine->frame.targets[target].item;
    scroll_reveal(engine, target);
    return true;
}
