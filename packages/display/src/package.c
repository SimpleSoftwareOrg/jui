#include "parts.h"

static const SdkComponent display_components[display_kind_count] = {
    [display_tree] = {0, display_tree_measure, display_tree_paint, 0, 0},
    [display_tree_item] = {display_item_constrain, display_item_measure, display_item_paint, display_item_event, 0},
    [display_timeline] = {display_timeline_constrain, display_timeline_measure, display_timeline_paint, 0, 0},
    [display_timeline_item] = {display_event_constrain, display_event_measure, display_event_paint, 0, 0},
    [display_qrcode] = {0, display_qr_measure, display_qr_paint, 0, 0},
    [display_picture] = {0, display_picture_measure, display_picture_paint, 0, 0},
};

const SdkPackage display_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = display_catalog_hash, .component_count = display_kind_count, .components = display_components};

const SdkPackage *display_package(void) {
    return &display_descriptor;
}

uint32_t display_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t display_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t display_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / display_halves : 0;
}

uint32_t display_fill(SdkSize max, uint32_t fallback) {
    return sdk_width(max) < sdk_pack_mask ? sdk_width(max) : fallback;
}

uint32_t display_choice(SdkNode node, uint32_t slot, uint32_t count) {
    int32_t value = sdk_number(node, slot);
    uint32_t result = 0;
    int32_t probe = 1;
    for (uint32_t i = 0; i < count; i++) {
        result = probe == value ? i : result;
        probe++;
    }
    return result;
}
