#include "parts.h"

static const uint8_t number_characters[] = "0123456789.-";
static const uint8_t date_characters[] = "0123456789-:T";

static bool is_date(SdkNode node) {
    return sdk_kind(node) == jui_basic_date_time;
}

static uint32_t value_slot(SdkNode node) {
    return is_date(node) ? jui_basic_date_value : jui_basic_field_value;
}

static uint32_t label_slot(SdkNode node) {
    return is_date(node) ? jui_basic_date_label : jui_basic_field_label;
}

static bool obscured(SdkNode node) {
    return !is_date(node) && sdk_number(node, jui_basic_field_variant) == jui_basic_field_obscured;
}

static uint32_t label_height(SdkNode node) {
    if (sdk_text_length(node, label_slot(node)) == 0) {
        return 0;
    }
    return sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
}

SdkSize basic_field_measure(SdkNode node, SdkSize max) {
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : basic_field_width;
    return sdk_size(width, label_height(node) + sdk_token(sdk_token_control_height));
}

static SdkPoint text_origin(SdkPoint field) {
    uint32_t inset = basic_centered(sdk_token(sdk_token_control_height), sdk_token(sdk_token_line_height_body));
    return sdk_point(sdk_left(field) + sdk_token(sdk_token_control_padding), sdk_top(field) + inset);
}

static uint32_t value_style(SdkNode node) {
    return obscured(node) ? sdk_style_body | sdk_text_masked : sdk_style_body;
}

static void paint_caret(SdkNode node, SdkPoint origin) {
    uint32_t slot = value_slot(node);
    uint32_t caret = sdk_text_edit(node, slot, sdk_edit_caret, 0);
    uint32_t anchor = sdk_text_edit(node, slot, sdk_edit_anchor, 0);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t caret_x = sdk_text_offset(node, slot, value_style(node), caret);
    uint32_t anchor_x = sdk_text_offset(node, slot, value_style(node), anchor);
    if (anchor_x != caret_x) {
        uint32_t from = anchor_x < caret_x ? anchor_x : caret_x;
        uint32_t span = anchor_x < caret_x ? caret_x - anchor_x : anchor_x - caret_x;
        sdk_rect(sdk_point(sdk_left(origin) + from, sdk_top(origin)), sdk_size(span, line), sdk_box_selection);
    }
    sdk_rect(sdk_point(sdk_left(origin) + caret_x, sdk_top(origin)), sdk_size(sdk_token(sdk_token_caret_width), line), sdk_box_caret);
}

static void paint_value(SdkNode node, SdkPoint origin) {
    if (sdk_text_length(node, value_slot(node)) > 0) {
        sdk_text_draw(node, value_slot(node), origin, value_style(node));
    } else if (!is_date(node)) {
        sdk_text_draw(node, jui_basic_field_placeholder, origin, sdk_style_placeholder);
    }
}

void basic_field_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t above = label_height(node);
    SdkPoint field = sdk_point(sdk_left(point), sdk_top(point) + above);
    SdkSize box = sdk_size(sdk_width(size), sdk_token(sdk_token_control_height));
    bool focused = sdk_focused(node) != 0;
    if (above > 0) {
        sdk_text_draw(node, label_slot(node), point, sdk_style_caption);
    }
    uint32_t state = (focused ? sdk_variant_focused : 0) | (sdk_hovered(node) != 0 ? sdk_variant_hover : 0);
    sdk_rect(field, box, sdk_box_field | state << sdk_variant_shift);
    sdk_clip(node, field, box);
    paint_value(node, text_origin(field));
    if (focused) {
        paint_caret(node, text_origin(field));
    }
    sdk_focus(node, field, box);
    sdk_a11y(node, is_date(node) ? sdk_role_date_time : sdk_role_textbox, label_slot(node));
    sdk_a11y_state(node, 0, obscured(node) ? sdk_slot_count : value_slot(node));
}

static bool listed(const uint8_t *characters, uint32_t count, uint32_t code_point) {
    bool found = false;
    for (uint32_t i = 0; i + 1 < count; i++) {
        found = found || characters[i] == code_point;
    }
    return found;
}

static bool accepts(SdkNode node, uint32_t code_point) {
    if (is_date(node)) {
        return listed(date_characters, sizeof date_characters, code_point);
    }
    if (sdk_number(node, jui_basic_field_variant) != jui_basic_field_number) {
        return true;
    }
    return listed(number_characters, sizeof number_characters, code_point);
}

static uint32_t step_back(uint32_t caret) {
    return caret > 0 ? caret - 1 : 0;
}

static uint32_t select_all(SdkNode node, uint32_t slot) {
    uint32_t start = sdk_text_edit(node, slot, sdk_edit_caret_to, 0);
    return sdk_text_edit(node, slot, sdk_edit_select_to, start + sdk_text_length(node, slot));
}

static uint32_t press_at(SdkNode node, uint32_t slot, SdkPoint where) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t offset = sdk_left(where) > padding ? sdk_left(where) - padding : 0;
    uint32_t caret = sdk_text_edit(node, slot, sdk_edit_caret_to, sdk_text_index(node, slot, value_style(node), offset));
    return caret != sdk_node_none ? 1 : 0;
}

static uint32_t typed(SdkNode node, uint32_t slot, uint32_t code_point) {
    if (!accepts(node, code_point)) {
        return 0;
    }
    return sdk_text_edit(node, slot, sdk_edit_insert, code_point) != sdk_node_none ? 1 : 0;
}

static uint32_t key_move(SdkNode node, uint32_t key, uint32_t caret) {
    uint32_t slot = value_slot(node);
    switch (key) {
    case sdk_key_left: return sdk_text_edit(node, slot, sdk_edit_caret_to, step_back(caret));
    case sdk_key_right: return sdk_text_edit(node, slot, sdk_edit_caret_to, caret + 1);
    case sdk_key_home: return sdk_text_edit(node, slot, sdk_edit_caret_to, 0);
    case sdk_key_end: return sdk_text_edit(node, slot, sdk_edit_caret_to, sdk_text_length(node, slot));
    case sdk_key_select_left: return sdk_text_edit(node, slot, sdk_edit_select_to, step_back(caret));
    case sdk_key_select_right: return sdk_text_edit(node, slot, sdk_edit_select_to, caret + 1);
    default: return sdk_node_none;
    }
}

static uint32_t key_edit(SdkNode node, uint32_t key, uint32_t caret) {
    uint32_t slot = value_slot(node);
    switch (key) {
    case sdk_key_backspace: return sdk_text_edit(node, slot, sdk_edit_erase_back, 0);
    case sdk_key_delete: return sdk_text_edit(node, slot, sdk_edit_erase_forward, 0);
    case sdk_key_select_all: return select_all(node, slot);
    default: return key_move(node, key, caret);
    }
}

uint32_t basic_field_event(SdkNode node, uint32_t kind, uint32_t argument) {
    uint32_t slot = value_slot(node);
    if (kind == sdk_event_press) {
        return press_at(node, slot, argument);
    }
    if (kind == sdk_event_text) {
        return typed(node, slot, argument);
    }
    if (kind == sdk_event_key) {
        uint32_t caret = sdk_text_edit(node, slot, sdk_edit_caret, 0);
        return key_edit(node, argument, caret) != sdk_node_none ? 1 : 0;
    }
    return 0;
}
