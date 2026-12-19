#include "parts.h"

static bool open_now(SdkNode node, uint32_t slot) {
    return sdk_number(node, slot) != 0;
}

static uint32_t list_height(SdkNode node) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        total += sdk_height(sdk_child_size(sdk_child(node, i)));
    }
    return total;
}

static void place_list(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t top = sdk_top(point);
    sdk_rect(point, sdk_size(sdk_width(size), list_height(node)), sdk_box_card);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        uint32_t height = sdk_height(sdk_child_size(option));
        sdk_place(option, sdk_point(sdk_left(point), top), sdk_size(sdk_width(size), height));
        top += height;
    }
}

SdkSize form_select_measure(SdkNode node, SdkSize max) {
    SdkSize field = form_field_measure(node, form_select_label, max);
    uint32_t list = open_now(node, form_select_open) ? list_height(node) : 0;
    return sdk_size(sdk_width(field), sdk_height(field) + list);
}

void form_select_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t field = form_field_line(node, form_select_label) + sdk_token(sdk_token_control_height);
    SdkPoint text = form_field_box(node, form_select_label, point, sdk_size(sdk_width(size), field));
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t right = sdk_left(point) + sdk_width(size) - form_less(sdk_width(size), icon + sdk_token(sdk_token_control_padding));
    if (sdk_data_count(node) == 0) {
        sdk_text_draw(node, form_select_placeholder, text, sdk_style_placeholder);
    }
    sdk_icon(sdk_point(right, sdk_top(point) + field - sdk_token(sdk_token_control_height) + form_centered(sdk_token(sdk_token_control_height), icon)),
             sdk_size(icon, icon), form_icon_down, sdk_style_body);
    if (open_now(node, form_select_open)) {
        place_list(node, sdk_point(sdk_left(point), sdk_top(point) + field), size);
    } else {
        form_hide_from(node, 0);
    }
    sdk_a11y(node, sdk_role_button, form_select_label);
}

uint32_t form_select_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool escaped = kind == sdk_event_key && argument == sdk_key_escape && open_now(node, form_select_open);
    if (kind == sdk_event_blur || escaped) {
        sdk_write_flag(node, form_select_open, 0);
        return 1;
    }
    if (!form_activates(kind, argument)) {
        return 0;
    }
    sdk_write_flag(node, form_select_open, open_now(node, form_select_open) ? 0 : 1);
    return 1;
}

SdkSize form_option_measure(SdkNode node, SdkSize max) {
    SdkSize label = sdk_text_size(node, form_select_option_label, sdk_style_body, 0);
    uint32_t padding = sdk_token(sdk_token_control_padding) * form_halves;
    return sdk_size(form_fill(max, sdk_width(label) + padding), sdk_token(sdk_token_control_height));
}

void form_option_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t box = form_chosen(node) ? sdk_box_selection : sdk_box_button_borderless;
    uint32_t state = sdk_focused(node) != 0 ? sdk_variant_focused : 0;
    uint32_t top = form_centered(sdk_height(size), sdk_token(sdk_token_line_height_body));
    sdk_rect(point, size, box | state << sdk_variant_shift);
    sdk_text_draw(node, form_select_option_label, sdk_point(sdk_left(point) + sdk_token(sdk_token_control_padding), sdk_top(point) + top), sdk_style_body);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_listitem, form_select_option_label);
}

uint32_t form_option_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!form_activates(kind, argument)) {
        return 0;
    }
    form_choose(node);
    return 1;
}

SdkSize form_suggest_measure(SdkNode node, SdkSize max) {
    SdkSize field = form_field_measure(node, form_auto_complete_label, max);
    bool showing = sdk_focused(node) != 0 && sdk_text_length(node, form_auto_complete_value) > 0;
    return sdk_size(sdk_width(field), sdk_height(field) + (showing ? list_height(node) : 0));
}

void form_suggest_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t field = form_field_line(node, form_auto_complete_label) + sdk_token(sdk_token_control_height);
    SdkPoint text = form_field_box(node, form_auto_complete_label, point, sdk_size(sdk_width(size), field));
    uint32_t length = sdk_text_length(node, form_auto_complete_value);
    uint32_t slot = length > 0 ? form_auto_complete_value : form_auto_complete_placeholder;
    sdk_text_draw(node, slot, text, length > 0 ? sdk_style_body : sdk_style_placeholder);
    if (sdk_focused(node) != 0) {
        uint32_t caret = sdk_text_offset(node, form_auto_complete_value, sdk_style_body, sdk_text_edit(node, form_auto_complete_value, sdk_edit_caret, 0));
        SdkSize bar = sdk_size(sdk_token(sdk_token_caret_width), sdk_token(sdk_token_line_height_body));
        sdk_rect(sdk_point(sdk_left(text) + caret, sdk_top(text)), bar, sdk_box_caret);
    }
    if (sdk_focused(node) != 0 && length > 0) {
        place_list(node, sdk_point(sdk_left(point), sdk_top(point) + field), size);
    } else {
        form_hide_from(node, 0);
    }
    sdk_a11y(node, sdk_role_textbox, form_auto_complete_label);
}

static uint32_t edit_key(SdkNode node, uint32_t key) {
    uint32_t slot = form_auto_complete_value;
    uint32_t caret = sdk_text_edit(node, slot, sdk_edit_caret, 0);
    switch (key) {
    case sdk_key_backspace: return sdk_text_edit(node, slot, sdk_edit_erase_back, 0);
    case sdk_key_delete: return sdk_text_edit(node, slot, sdk_edit_erase_forward, 0);
    case sdk_key_left: return sdk_text_edit(node, slot, sdk_edit_caret_to, caret > 0 ? caret - 1 : 0);
    case sdk_key_right: return sdk_text_edit(node, slot, sdk_edit_caret_to, caret + 1);
    default: return sdk_node_none;
    }
}

uint32_t form_suggest_event(SdkNode node, uint32_t kind, uint32_t argument) {
    uint32_t done = sdk_node_none;
    if (kind == sdk_event_text) {
        done = sdk_text_edit(node, form_auto_complete_value, sdk_edit_insert, argument);
    } else if (kind == sdk_event_key) {
        done = edit_key(node, argument);
    }
    if (done == sdk_node_none) {
        return kind == sdk_event_press ? 1 : 0;
    }
    sdk_action(node, form_auto_complete_action);
    return 1;
}
