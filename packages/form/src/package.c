#include "parts.h"

static void form_constrain(SdkNode node, SdkSize max) {
    uint32_t kind = form_is_pane(node) ? form_kind_count : sdk_kind(node);
    if (kind == form_select) {
        form_select_constrain(node, max);
    } else if (kind == form_auto_complete) {
        form_suggest_constrain(node, max);
    } else if (kind == form_money_input) {
        form_money_constrain(node, max);
    } else if (kind == form_date_range_picker) {
        form_range_constrain(node, max);
    } else if (kind == form_when_input) {
        form_when_constrain(node, max);
    } else if (kind == form_form) {
        form_layout_constrain(node, max);
    }
}

bool form_is_pane(SdkNode node) {
    SdkNode parent = sdk_parent(node);
    return parent != sdk_node_none && sdk_identity(parent) == sdk_identity(node);
}

static const SdkComponent form_components[form_kind_count] = {
    [form_select] = {form_constrain, form_select_measure, form_select_paint, form_select_event,
                     sdk_value_scrolls_all | (sdk_value_slot + form_select_value)},
    [form_select_option] = {0, form_option_measure, form_option_paint, form_option_event, 0},
    [form_auto_complete] = {form_constrain, form_suggest_measure, form_suggest_paint, form_suggest_event,
                            sdk_value_scrolls_all | (sdk_value_slot + form_auto_complete_value)},
    [form_date_range_picker] = {form_constrain, form_range_measure, form_range_paint, form_range_event,
                                sdk_value_scrolls_all | sdk_value_scrolls_rest | sdk_value_pair | (sdk_value_slot + form_date_range_picker_end)},
    [form_calendar] = {0, form_calendar_measure, form_calendar_paint, form_calendar_event, sdk_value_open + sdk_value_slot + form_calendar_value},
    [form_money_input] = {form_constrain, form_money_measure, form_money_paint, form_money_event,
                          sdk_value_wide + sdk_value_slot + form_money_input_value},
    [form_form] = {form_constrain, form_layout_measure, form_layout_paint, 0, sdk_value_form},
    [form_form_item] = {0, form_item_measure, form_item_paint, 0, 0},
    [form_calendar_entry] = {0, form_entry_measure, form_entry_paint, form_entry_event, 0},
    [form_when_input] = {form_constrain, form_when_measure, form_when_paint, form_when_event,
                         sdk_value_scrolls_all | sdk_value_scrolls_rest | (sdk_value_slot + form_when_input_value)},
};

const SdkPackage form_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = form_catalog_hash, .component_count = form_kind_count, .components = form_components};

const SdkPackage *form_package(void) {
    return &form_descriptor;
}

uint32_t form_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t form_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t form_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / form_halves : 0;
}

uint32_t form_fill(SdkSize max, uint32_t fallback) {
    return sdk_width(max) < sdk_pack_mask ? sdk_width(max) : fallback;
}

void form_panel_place(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_overlay_box(node, point, size, sdk_box_popup);
    sdk_place(sdk_child(node, 0), point, size);
}

void form_hide_from(SdkNode node, uint32_t first) {
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        sdk_hide(sdk_child(node, i));
    }
}

bool form_activates(uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    return key || (kind == sdk_event_release && argument != 0);
}

uint32_t form_held(uint32_t kind) {
    return kind == sdk_event_press ? 1 : 0;
}

uint32_t form_field_line(SdkNode node, uint32_t label) {
    bool labelled = label != sdk_slot_count && sdk_text_length(node, label) > 0;
    return labelled ? sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap) : 0;
}

uint32_t form_text_lines(SdkNode node, uint32_t slot, uint32_t style, uint32_t width) {
    uint32_t line = sdk_token(style == sdk_style_note ? sdk_token_line_height_caption : sdk_token_line_height_body);
    return form_more(line, sdk_height(sdk_text_size(node, slot, style, width)));
}

uint32_t form_field_height(SdkNode node, uint32_t label) {
    return form_field_line(node, label) + sdk_token(sdk_token_control_height);
}

SdkSize form_field_measure(SdkNode node, uint32_t label, SdkSize max) {
    return sdk_size(form_fill(max, form_field_width), form_field_height(node, label));
}

static SdkPoint framed(SdkNode node, uint32_t label, FormBox box, uint32_t extra) {
    SdkPoint point = box.point;
    SdkSize size = box.size;
    uint32_t top = sdk_top(point) + form_field_line(node, label);
    SdkPoint where = sdk_hover_point(node);
    bool over = sdk_hovered(node) != 0 && (where == sdk_hover_none || sdk_top(where) < top - sdk_top(point) + sdk_height(size));
    uint32_t state = (over ? sdk_variant_hover : 0) | (sdk_focused(node) != 0 ? sdk_variant_focused : 0) | extra;
    sdk_text_draw_width(node, label, point, sdk_style_caption | sdk_text_one_line | sdk_width(size) << sdk_text_width_shift);
    sdk_rect(sdk_point(sdk_left(point), top), sdk_size(sdk_width(size), sdk_height(size)), sdk_box_field | state << sdk_variant_shift);
    uint32_t inner = form_centered(sdk_token(sdk_token_control_height), sdk_token(sdk_token_line_height_body));
    return sdk_point(sdk_left(point) + sdk_token(sdk_token_control_padding), top + inner);
}

SdkPoint form_field_draw(SdkNode node, uint32_t label, SdkPoint point, SdkSize size) {
    uint32_t line = form_field_line(node, label);
    return framed(node, label, (FormBox){point, sdk_size(sdk_width(size), sdk_height(size) - line)}, 0);
}

SdkPoint form_field_marked(SdkNode node, uint32_t label, FormBox box, uint32_t extra) {
    FormBox control = {box.point, sdk_size(sdk_width(box.size), sdk_token(sdk_token_control_height))};
    return framed(node, label, control, extra);
}

SdkPoint form_field_box(SdkNode node, uint32_t label, SdkPoint point, SdkSize size) {
    return form_field_box_marked(node, label, (FormBox){point, size}, 0);
}

SdkPoint form_field_box_marked(SdkNode node, uint32_t label, FormBox box, uint32_t extra) {
    SdkPoint point = box.point;
    uint32_t top = sdk_top(point) + form_field_line(node, label);
    sdk_focus(node, sdk_point(sdk_left(point), top), sdk_size(sdk_width(box.size), sdk_token(sdk_token_control_height)));
    return form_field_marked(node, label, box, extra);
}

uint32_t form_states(SdkNode node) {
    uint32_t states = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    return states | (sdk_pressed(node) != 0 ? sdk_variant_pressed : 0);
}
