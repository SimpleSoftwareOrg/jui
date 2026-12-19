#include "parts.h"

enum {
    choice_width = 240,
    cursor_none = 0
};

static uint32_t label_height(SdkNode node) {
    bool labelled = sdk_text_length(node, jui_basic_choice_label) > 0;
    return labelled ? sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap) : 0;
}

static bool chips(SdkNode node) {
    return sdk_number(node, jui_basic_choice_display) == jui_basic_choice_chips;
}

static uint32_t option_label(uint32_t index) {
    return sdk_option(jui_basic_choice_options, index, sdk_option_label);
}

static uint32_t option_width(SdkNode node, uint32_t index) {
    uint32_t text = sdk_width(sdk_text_size(node, option_label(index), sdk_style_body, 0));
    if (chips(node)) {
        return text + sdk_token(sdk_token_control_padding) * basic_halves;
    }
    return sdk_token(sdk_token_check_size) + sdk_token(sdk_token_gap) + text;
}

static SdkPoint option_at(SdkNode node, uint32_t index, uint32_t width) {
    uint32_t row = sdk_token(sdk_token_control_height) + sdk_token(sdk_token_gap);
    uint32_t left = 0;
    uint32_t top = label_height(node);
    for (uint32_t i = 0; i <= index; i++) {
        uint32_t span = option_width(node, i);
        bool wrap = !chips(node) ? i > 0 : left > 0 && left + span > width;
        top += wrap ? row : 0;
        left = wrap ? 0 : left;
        left += i < index ? span + sdk_token(sdk_token_gap) : 0;
    }
    return sdk_point(left, top);
}

static uint32_t message_index(SdkNode node) {
    return sdk_check_failed(node, jui_basic_choice_checks);
}

SdkSize basic_choice_measure(SdkNode node, SdkSize max) {
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : choice_width;
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t height = count > 0 ? sdk_top(option_at(node, count - 1, width)) + sdk_token(sdk_token_control_height) : label_height(node);
    height += message_index(node) != 0 ? sdk_token(sdk_token_line_height_caption) : 0;
    return sdk_size(width, height);
}

static bool chosen(SdkNode node, uint32_t index) {
    return sdk_list_contains(node, jui_basic_choice_value, sdk_option(jui_basic_choice_options, index, sdk_option_value)) != 0;
}

static uint32_t cursor_states(SdkNode node, uint32_t index) {
    return sdk_focus_visible(node) != 0 && sdk_state(node) == index + 1 ? sdk_variant_focused : 0;
}

static void paint_chip(SdkNode node, uint32_t index, SdkPoint corner) {
    bool selected = chosen(node, index);
    uint32_t height = sdk_token(sdk_token_control_height);
    uint32_t box = (selected ? sdk_box_button_primary : sdk_box_button) | cursor_states(node, index) << sdk_variant_shift;
    sdk_rect(corner, sdk_size(option_width(node, index), height), box);
    uint32_t top = sdk_top(corner) + basic_centered(height, sdk_token(sdk_token_line_height_body));
    SdkPoint text = sdk_point(sdk_left(corner) + sdk_token(sdk_token_control_padding), top);
    sdk_text_draw(node, option_label(index), text, selected ? sdk_style_inverse : sdk_style_body);
}

static void paint_check(SdkNode node, uint32_t index, SdkPoint corner) {
    uint32_t mark = sdk_token(sdk_token_check_size);
    uint32_t height = sdk_token(sdk_token_control_height);
    uint32_t box = (chosen(node, index) ? sdk_box_check_on : sdk_box_check_off) | cursor_states(node, index) << sdk_variant_shift;
    sdk_rect(sdk_point(sdk_left(corner), sdk_top(corner) + basic_centered(height, mark)), sdk_size(mark, mark), box);
    uint32_t top = sdk_top(corner) + basic_centered(height, sdk_token(sdk_token_line_height_body));
    sdk_text_draw(node, option_label(index), sdk_point(sdk_left(corner) + mark + sdk_token(sdk_token_gap), top), sdk_style_body);
}

static void paint_message(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t failed = message_index(node);
    if (failed == 0) {
        return;
    }
    uint32_t line = sdk_token(sdk_token_line_height_caption);
    uint32_t top = sdk_height(size) > line ? sdk_height(size) - line : 0;
    SdkPoint below = sdk_point(sdk_left(point), sdk_top(point) + top);
    sdk_text_draw(node, sdk_option(jui_basic_choice_checks, failed - 1, sdk_option_message), below, sdk_style_caption);
}

void basic_choice_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw(node, jui_basic_choice_label, point, sdk_style_caption);
    for (uint32_t i = 0; i < sdk_option_count(node, jui_basic_choice_options); i++) {
        SdkPoint offset = option_at(node, i, sdk_width(size));
        SdkPoint corner = sdk_point(sdk_left(point) + sdk_left(offset), sdk_top(point) + sdk_top(offset));
        if (chips(node)) {
            paint_chip(node, i, corner);
        } else {
            paint_check(node, i, corner);
        }
    }
    paint_message(node, point, size);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_group, jui_basic_choice_label);
    sdk_a11y_state(node, message_index(node) != 0 ? sdk_a11y_invalid : 0, sdk_slot_count);
}

static uint32_t toggle(SdkNode node, uint32_t index) {
    bool many = sdk_number(node, jui_basic_choice_variant) == jui_basic_choice_multiple;
    if (index >= sdk_option_count(node, jui_basic_choice_options)) {
        return 1;
    }
    sdk_set_state(node, index + 1);
    sdk_list_toggle(node, jui_basic_choice_value, sdk_option(jui_basic_choice_options, index, sdk_option_value), many ? 0 : 1);
    return 1;
}

static uint32_t index_at(SdkNode node, SdkPoint where) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t height = sdk_token(sdk_token_control_height);
    for (uint32_t i = 0; i < count; i++) {
        SdkPoint corner = option_at(node, i, width);
        bool across = sdk_left(where) >= sdk_left(corner) && sdk_left(where) < sdk_left(corner) + option_width(node, i);
        if (across && sdk_top(where) >= sdk_top(corner) && sdk_top(where) < sdk_top(corner) + height) {
            return i;
        }
    }
    return count;
}

static uint32_t moved(SdkNode node, uint32_t key) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t cursor = sdk_state(node) == cursor_none ? 0 : sdk_state(node) - 1;
    bool back = key == sdk_key_left || key == sdk_key_up;
    uint32_t next = back ? (cursor > 0 ? cursor - 1 : 0) : (cursor + 1 < count ? cursor + 1 : cursor);
    sdk_set_state(node, count > 0 ? next + 1 : cursor_none);
    return 1;
}

static uint32_t pointer_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press) {
        uint32_t index = index_at(node, argument);
        sdk_set_state(node, index < sdk_option_count(node, jui_basic_choice_options) ? index + 1 : cursor_none);
        return 1;
    }
    return argument != 0 && sdk_state(node) != cursor_none ? toggle(node, sdk_state(node) - 1) : 1;
}

static uint32_t key_event(SdkNode node, uint32_t key) {
    if (key == sdk_key_space || key == sdk_key_enter) {
        return toggle(node, sdk_state(node) == cursor_none ? 0 : sdk_state(node) - 1);
    }
    bool arrow = key == sdk_key_left || key == sdk_key_right || key == sdk_key_up || key == sdk_key_down;
    return arrow ? moved(node, key) : 0;
}

uint32_t basic_choice_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press || kind == sdk_event_release) {
        return pointer_event(node, kind, argument);
    }
    return kind == sdk_event_key ? key_event(node, argument) : 0;
}
