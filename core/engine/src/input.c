#include "parts.h"

bool parts_inside(JuiRect rect, SdkPoint point) {
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    return left >= sdk_left(rect.point) && top >= sdk_top(rect.point) && left - sdk_left(rect.point) < sdk_width(rect.size) &&
           top - sdk_top(rect.point) < sdk_height(rect.size);
}

static uint32_t target_at(const JuiFrame *frame, SdkPoint point) {
    for (uint32_t i = frame->target_count; i > 0; i--) {
        if (parts_inside(frame->targets[i - 1].rect, point)) {
            return i - 1;
        }
    }
    return jui_row_none;
}

static uint32_t target_of(const JuiFrame *frame, uint32_t row, uint32_t item) {
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].row == row && frame->targets[i].item == item) {
            return i;
        }
    }
    return jui_row_none;
}

static SdkPoint relative(JuiRect rect, SdkPoint point) {
    return sdk_point(sdk_left(point) - sdk_left(rect.point), sdk_top(point) - sdk_top(rect.point));
}

static void focus_on(JuiEngine *engine, const JuiTarget *target) {
    if (engine->focus.row != target->row || engine->focus.item != target->item) {
        engine->focus.row = target->row;
        engine->focus.item = target->item;
        engine->focus.caret = 0;
        engine->focus.anchor = 0;
    }
}

static void press(JuiEngine *engine, SdkPoint point) {
    uint32_t index = target_at(&engine->frame, point);
    engine->focus.keyboard = false;
    if (index == jui_row_none) {
        engine->focus.row = jui_row_none;
        return;
    }
    const JuiTarget *target = &engine->frame.targets[index];
    focus_on(engine, target);
    engine->focus.pressed_row = target->row;
    if (parts_event(engine, target->node, sdk_event_press, relative(target->rect, point)) == 0) {
        engine->focus.pressed_row = jui_row_none;
    }
}

static void release(JuiEngine *engine, SdkPoint point) {
    uint32_t index = target_of(&engine->frame, engine->focus.pressed_row, engine->focus.item);
    engine->focus.pressed_row = jui_row_none;
    if (index != jui_row_none) {
        const JuiTarget *target = &engine->frame.targets[index];
        uint32_t handled = parts_event(engine, target->node, sdk_event_release, parts_inside(target->rect, point) ? 1 : 0);
        (void)handled;
    }
}

void parts_cancel_press(JuiEngine *engine) {
    uint32_t index = target_of(&engine->frame, engine->focus.pressed_row, engine->focus.item);
    engine->focus.pressed_row = jui_row_none;
    if (index != jui_row_none) {
        uint32_t handled = parts_event(engine, engine->frame.targets[index].node, sdk_event_release, 0);
        (void)handled;
    }
}

static uint32_t deepest_at(const JuiFrame *frame, SdkPoint point) {
    for (uint32_t node = frame->nodes; node > 0; node--) {
        JuiRect rect = {frame->point[node - 1], frame->size[node - 1]};
        if (parts_inside(rect, point)) {
            return node - 1;
        }
    }
    return jui_row_none;
}

static void scroll(JuiEngine *engine, SdkPoint point, uint32_t amount) {
    uint32_t node = scroll_wheel(engine, point, amount) ? jui_row_none : deepest_at(&engine->frame, point);
    while (node != jui_row_none && parts_event(engine, node, sdk_event_scroll, amount) == 0) {
        node = engine->frame.parent[node];
    }
}

static void hover(JuiEngine *engine, SdkPoint point) {
    uint32_t index = target_at(&engine->frame, point);
    engine->focus.hover_row = index == jui_row_none ? jui_row_none : engine->frame.targets[index].row;
    engine->focus.hover_item = index == jui_row_none ? jui_row_none : engine->frame.targets[index].item;
}

static void leave(JuiEngine *engine) {
    engine->focus.hover_row = jui_row_none;
    engine->focus.hover_item = jui_row_none;
    bool dragged = scroll_release(engine);
    (void)dragged;
    parts_cancel_press(engine);
}

void input_pointer(JuiEngine *engine, const PointerInput *pointer) {
    jui_frame_enter(engine);
    if (pointer->phase == jui_pointer_down) {
        scroll_press(engine, pointer->point, pointer->time);
        press(engine, pointer->point);
    } else if (pointer->phase == jui_pointer_up) {
        bool dragged = scroll_release(engine);
        engine->focus.pressed_row = dragged ? jui_row_none : engine->focus.pressed_row;
        release(engine, pointer->point);
    } else if (pointer->phase == jui_pointer_scroll) {
        scroll(engine, pointer->point, pointer->amount);
    } else if (pointer->phase == jui_pointer_leave) {
        leave(engine);
    } else if (!scroll_move(engine, pointer->point, pointer->time)) {
        hover(engine, pointer->point);
    }
}

typedef struct {
    uint64_t key;
    uint32_t index;
} Order;

static uint64_t order_key(const JuiFrame *frame, uint32_t index) {
    const JuiRect *rect = &frame->targets[index].rect;
    uint64_t place = (uint64_t)sdk_top(rect->point) << sdk_pack_shift | sdk_left(rect->point);
    return (place << sdk_pack_shift << sdk_pack_shift | index) + 1;
}

static bool better(Order candidate, Order best, uint64_t current, bool backward) {
    bool beyond = backward ? candidate.key < current : candidate.key > current;
    bool closer = best.index == jui_row_none || (backward ? candidate.key > best.key : candidate.key < best.key);
    return beyond && closer;
}

static uint32_t next_target(const JuiFrame *frame, uint64_t current, bool backward) {
    Order best = {0, jui_row_none};
    for (uint32_t i = 0; i < frame->target_count; i++) {
        Order candidate = {order_key(frame, i), i};
        best = better(candidate, best, current, backward) ? candidate : best;
    }
    return best.index;
}

static void move_focus(JuiEngine *engine, bool backward) {
    const JuiFrame *frame = &engine->frame;
    uint32_t index = target_of(frame, engine->focus.row, engine->focus.item);
    uint64_t current = index != jui_row_none ? order_key(frame, index) : backward ? UINT64_MAX : 0;
    uint32_t next = next_target(frame, current, backward);
    if (next == jui_row_none) {
        next = next_target(frame, backward ? UINT64_MAX : 0, backward);
    }
    if (next != jui_row_none) {
        focus_on(engine, &frame->targets[next]);
        scroll_reveal(engine, next);
    }
}

void input_key(JuiEngine *engine, uint32_t key) {
    jui_frame_enter(engine);
    engine->focus.keyboard = true;
    if (key == sdk_key_tab || key == sdk_key_back_tab) {
        move_focus(engine, key == sdk_key_back_tab);
        return;
    }
    uint32_t index = target_of(&engine->frame, engine->focus.row, engine->focus.item);
    uint32_t handled = index != jui_row_none ? parts_event(engine, engine->frame.targets[index].node, sdk_event_key, key) : 0;
    if (handled == 0) {
        bool scrolled = scroll_key(engine, key);
        (void)scrolled;
    }
}

uint32_t parts_focused_target(const JuiEngine *engine) {
    return target_of(&engine->frame, engine->focus.row, engine->focus.item);
}

void input_text(JuiEngine *engine, uint32_t code_point) {
    jui_frame_enter(engine);
    uint32_t index = target_of(&engine->frame, engine->focus.row, engine->focus.item);
    if (index != jui_row_none) {
        uint32_t handled = parts_event(engine, engine->frame.targets[index].node, sdk_event_text, code_point);
        (void)handled;
    }
}
