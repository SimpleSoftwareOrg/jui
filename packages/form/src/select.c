#include "parts.h"

static bool open_now(SdkNode node) {
    return sdk_number(node, form_select_open) != 0;
}

static bool multiple(SdkNode node) {
    return sdk_number(node, form_select_mode) == form_select_mode_multiple;
}

bool form_chosen(SdkNode option) {
    return sdk_list_has(option, sdk_parent(option), form_select_value, form_select_option_value) != 0;
}

static void close_list(SdkNode node) {
    sdk_write_flag(node, form_select_open, 0);
    sdk_set_state(node, 0);
}

void form_choose(SdkNode option) {
    SdkNode select = sdk_parent(option);
    if (multiple(select)) {
        sdk_list_flip(option, select, form_select_value, form_select_option_value);
        return;
    }
    sdk_list_pick(option, select, form_select_value, form_select_option_value);
    close_list(select);
    sdk_focus_move(select);
}

static bool focus_within(SdkNode node) {
    bool within = sdk_focused(node) != 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        within = within || sdk_focused(sdk_child(node, i)) != 0;
    }
    return within;
}

static bool stays_open(SdkNode node) {
    bool within = focus_within(node);
    if (open_now(node) && !within && sdk_state(node) != 0) {
        close_list(node);
        return false;
    }
    if (sdk_state(node) != (within ? 1u : 0u) && open_now(node)) {
        sdk_set_state(node, within ? 1 : 0);
    }
    return open_now(node);
}

void form_select_constrain(SdkNode node, SdkSize max) {
    if (open_now(node) && max != 0 && sdk_child_count(node) > 0) {
        sdk_overlay_children(node, 0, sdk_overlay_anchored);
    }
}

SdkSize form_select_measure(SdkNode node, SdkSize max) {
    return form_field_measure(node, form_select_label, max);
}

static void place_list(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        uint32_t height = sdk_height(sdk_child_size(option));
        sdk_place(option, sdk_point(sdk_left(point), top), sdk_size(width, height));
        top += height;
    }
    sdk_overlay_box(node, point, sdk_size(width, top - sdk_top(point)), sdk_box_popup);
}

static bool draw_chosen(SdkNode node, SdkPoint text) {
    uint32_t left = sdk_left(text);
    uint32_t gap = sdk_token(sdk_token_gap);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        if (form_chosen(option)) {
            sdk_text_draw(option, form_select_option_label, sdk_point(left, sdk_top(text)), sdk_style_body | sdk_text_one_line);
            left += sdk_width(sdk_text_size(option, form_select_option_label, sdk_style_body, 0)) + gap;
        }
    }
    return left != sdk_left(text);
}

static void append_label(SdkNode option) {
    for (uint32_t i = 0;; i++) {
        uint32_t byte = sdk_text_byte(option, form_select_option_label, i);
        if (byte == sdk_byte_end || sdk_scratch_put(byte) == 0) {
            return;
        }
    }
}

static bool speak_chosen(SdkNode node) {
    bool any = false;
    sdk_scratch_clear();
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        if (form_chosen(option)) {
            if (any) {
                (void)sdk_scratch_put(',');
                (void)sdk_scratch_put(' ');
            }
            append_label(option);
            any = true;
        }
    }
    return any;
}

static void expose(SdkNode node, bool open) {
    uint32_t flags = sdk_a11y_has_expanded | (open ? sdk_a11y_expanded : 0);
    sdk_a11y(node, sdk_role_combobox, form_select_label);
    if (speak_chosen(node)) {
        sdk_a11y_state(node, flags, sdk_ref_scratch);
        return;
    }
    sdk_a11y_state(node, flags, sdk_slot_count);
    sdk_a11y_description(node, form_select_placeholder);
}

static void paint_arrow(SdkPoint point, SdkSize size, uint32_t field) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t control = sdk_token(sdk_token_control_height);
    uint32_t right = sdk_left(point) + sdk_width(size) - form_less(sdk_width(size), icon + sdk_token(sdk_token_control_padding));
    SdkPoint corner = sdk_point(right, sdk_top(point) + field - control + form_centered(control, icon));
    sdk_icon(corner, sdk_size(icon, icon), form_icon_down, sdk_style_body);
}

void form_select_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t field = form_field_line(node, form_select_label) + sdk_token(sdk_token_control_height);
    SdkPoint text = form_field_box(node, form_select_label, point, sdk_size(sdk_width(size), field));
    if (!draw_chosen(node, text)) {
        sdk_text_draw(node, form_select_placeholder, text, sdk_style_placeholder | sdk_text_one_line);
    }
    paint_arrow(point, size, field);
    bool open = stays_open(node);
    if (open) {
        place_list(node, sdk_point(sdk_left(point), sdk_top(point) + field), sdk_width(size));
    } else {
        form_hide_from(node, 0);
    }
    expose(node, open);
}

static uint32_t enter_list(SdkNode node, bool last) {
    uint32_t count = sdk_child_count(node);
    if (!open_now(node)) {
        sdk_write_flag(node, form_select_open, 1);
        return 1;
    }
    if (count > 0) {
        sdk_focus_move(sdk_child(node, last ? count - 1 : 0));
    }
    return 1;
}

uint32_t form_select_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key;
    if (kind == sdk_event_dismiss || (key && argument == sdk_key_escape && open_now(node))) {
        close_list(node);
        return 1;
    }
    if (key && (argument == sdk_key_down || argument == sdk_key_up)) {
        return enter_list(node, argument == sdk_key_up);
    }
    if (!form_activates(kind, argument)) {
        return form_held(kind);
    }
    sdk_write_flag(node, form_select_open, open_now(node) ? 0 : 1);
    return 1;
}
