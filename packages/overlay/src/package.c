#include "parts.h"

static const SdkComponent overlay_components[overlay_kind_count] = {
    [overlay_dialog] = {overlay_dialog_constrain, overlay_dialog_measure, overlay_dialog_paint, overlay_dialog_event, sdk_value_lifted},
    [overlay_sheet] = {overlay_sheet_constrain, overlay_sheet_measure, overlay_sheet_paint, overlay_sheet_event, sdk_value_lifted},
    [overlay_popover] = {overlay_popover_constrain, overlay_anchor_measure, overlay_popover_paint, overlay_popover_event, 0},
    [overlay_tooltip] = {0, overlay_anchor_measure, overlay_tooltip_paint, overlay_tooltip_event, 0},
    [overlay_toast] = {overlay_toast_constrain, overlay_toast_measure, overlay_toast_paint, overlay_toast_event, sdk_value_lifted},
    [overlay_menu] = {overlay_menu_constrain, overlay_anchor_measure, overlay_menu_paint, overlay_menu_event, 0},
    [overlay_menu_item] = {0, overlay_item_measure, overlay_item_paint, overlay_item_event, 0},
    [overlay_context_menu] = {overlay_context_constrain, overlay_anchor_measure, overlay_context_paint, overlay_context_event, 0},
};

const SdkPackage overlay_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = overlay_catalog_hash, .component_count = overlay_kind_count, .components = overlay_components};

const SdkPackage *overlay_package(void) {
    return &overlay_descriptor;
}

uint32_t overlay_choice(SdkNode node, uint32_t slot, uint32_t count) {
    int32_t value = sdk_number(node, slot);
    uint32_t result = 0;
    int32_t probe = 1;
    for (uint32_t i = 0; i < count; i++) {
        result = probe == value ? i : result;
        probe++;
    }
    return result;
}

uint32_t overlay_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t overlay_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t overlay_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / overlay_halves : 0;
}

uint32_t overlay_bounded(SdkSize max, uint32_t preferred) {
    return sdk_width(max) < sdk_pack_mask ? overlay_less(sdk_width(max), preferred) : preferred;
}

uint32_t overlay_column(void) {
    return sdk_axis_vertical << sdk_stack_axis_shift | sdk_justify_start << sdk_stack_justify_shift |
           sdk_align_stretch << sdk_stack_align_shift | sdk_token_gap << sdk_stack_gap_shift;
}

void overlay_hide_from(SdkNode node, uint32_t first) {
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        sdk_hide(sdk_child(node, i));
    }
}

bool overlay_shown(SdkNode node, uint32_t slot) {
    return sdk_number(node, slot) != 0;
}

uint32_t overlay_heading(SdkNode node, uint32_t slot, uint32_t width) {
    if (sdk_text_length(node, slot) == 0) {
        return 0;
    }
    return sdk_height(sdk_text_size(node, slot, sdk_style_strong, width)) + sdk_token(sdk_token_gap);
}

bool overlay_activates(SdkNode node, uint32_t kind, uint32_t argument) {
    bool activate = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    (void)node;
    return activate || (kind == sdk_event_release && argument != 0);
}

uint32_t overlay_states(SdkNode node) {
    uint32_t states = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    states |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    return states | (sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0);
}

bool overlay_closing(uint32_t kind, uint32_t argument) {
    return kind == sdk_event_dismiss || (kind == sdk_event_key && argument == sdk_key_escape);
}

bool overlay_live(SdkNode node, uint32_t slot, SdkSize max) {
    return max != 0 && overlay_shown(node, slot);
}

bool overlay_focus_within(SdkNode node) {
    bool within = sdk_focused(node) != 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        within = within || sdk_focused(sdk_child(node, i)) != 0;
    }
    return within;
}

void overlay_settle(SdkNode node, uint32_t state) {
    if (sdk_state(node) != state) {
        sdk_set_state(node, state);
    }
}
