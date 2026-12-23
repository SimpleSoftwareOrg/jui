#include "parts.h"

static bool forward(SdkNode node) {
    return sdk_number(node, edit_history_button_direction) == edit_history_button_direction_redo;
}

static bool enabled(SdkNode node) {
    uint32_t wanted = forward(node) ? sdk_history_can_redo : sdk_history_can_undo;
    return (sdk_history(node) & wanted) != 0;
}

static uint32_t padding(void) {
    return sdk_token(sdk_token_control_padding);
}

static uint32_t centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / edit_halves : 0;
}

void edit_button_constrain(SdkNode node, SdkSize max) {
    uint32_t room = sdk_width(max) > padding() + padding() ? sdk_width(max) - padding() - padding() : 0;
    if (sdk_child_count(node) > 0) {
        sdk_constrain(sdk_child(node, 0), sdk_size(room, sdk_height(max)));
    }
}

SdkSize edit_button_measure(SdkNode node, SdkSize max) {
    (void)max;
    SdkSize label = sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
    uint32_t height = sdk_height(label) > sdk_token(sdk_token_control_height) ? sdk_height(label) : sdk_token(sdk_token_control_height);
    return sdk_size(sdk_width(label) + padding() + padding(), height);
}

static uint32_t states(SdkNode node) {
    uint32_t focused = sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0;
    if (!enabled(node)) {
        return sdk_variant_disabled | focused;
    }
    uint32_t state = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    state |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    return state | focused;
}

static void place_label(SdkNode node, SdkPoint point, SdkSize size) {
    SdkNode child = sdk_child(node, 0);
    SdkSize label = sdk_child_size(child);
    uint32_t width = sdk_width(label) < sdk_width(size) ? sdk_width(label) : sdk_width(size);
    uint32_t height = sdk_height(label) < sdk_height(size) ? sdk_height(label) : sdk_height(size);
    uint32_t left = sdk_left(point) + centered(sdk_width(size), width);
    sdk_place(child, sdk_point(left, sdk_top(point) + centered(sdk_height(size), height)), sdk_size(width, height));
}

void edit_button_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_button | states(node) << sdk_variant_shift);
    if (sdk_child_count(node) > 0) {
        place_label(node, point, size);
    }
    if (enabled(node)) {
        sdk_focus(node, point, size);
    }
    sdk_a11y(node, sdk_role_button, sdk_slot_count);
    sdk_a11y_state(node, enabled(node) ? 0 : sdk_a11y_disabled, sdk_slot_count);
}

uint32_t edit_button_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    if (kind == sdk_event_press) {
        return 1;
    }
    if (!key && (kind != sdk_event_release || argument == 0)) {
        return 0;
    }
    uint32_t changed = edit_step(node, forward(node));
    (void)changed;
    return 1;
}
