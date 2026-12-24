#include "parts.h"

static const SdkComponent pos_components[pos_kind_count] = {
    [pos_keypad] = {0, pos_keypad_measure, pos_keypad_paint, pos_keypad_event, sdk_value_number + sdk_value_slot + pos_keypad_value},
    [pos_product_grid] = {pos_grid_constrain, pos_grid_measure, pos_grid_paint, 0, 0},
    [pos_product_tile] = {0, pos_tile_measure, pos_tile_paint, pos_tile_event, 0},
    [pos_cart_line] = {0, pos_line_measure, pos_line_paint, pos_line_event, sdk_value_number + sdk_value_slot + pos_cart_line_quantity},
};

const SdkPackage pos_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = pos_catalog_hash, .component_count = pos_kind_count, .components = pos_components};

const SdkPackage *pos_package(void) {
    return &pos_descriptor;
}

uint32_t pos_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t pos_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t pos_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / pos_halves : 0;
}

uint32_t pos_fill(SdkSize max, uint32_t fallback) {
    return sdk_width(max) < sdk_pack_mask ? sdk_width(max) : fallback;
}

uint32_t pos_states(SdkNode node) {
    uint32_t states = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    states |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    return states | (sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0);
}

bool pos_activates(uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    return key || (kind == sdk_event_release && argument != 0);
}
