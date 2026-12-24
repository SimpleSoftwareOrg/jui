#include "parts.h"

static const SdkComponent nav_components[nav_kind_count] = {
    [nav_nav_host] = {nav_host_constrain, nav_host_measure, nav_host_paint, nav_host_event, sdk_value_passes},
    [nav_nav_item] = {0, nav_item_measure, nav_item_paint, nav_item_event, 0},
    [nav_nav_bar] = {nav_edge_constrain, nav_bar_measure, nav_bar_paint, 0, 0},
    [nav_navigation_rail] = {nav_edge_constrain, nav_rail_measure, nav_rail_paint, 0, 0},
    [nav_drawer] = {nav_drawer_constrain, nav_drawer_measure, nav_drawer_paint, nav_drawer_event, sdk_value_lifted},
    [nav_breadcrumb] = {0, nav_crumbs_measure, nav_crumbs_paint, 0, 0},
    [nav_steps] = {0, nav_steps_measure, nav_steps_paint, 0, 0},
};

const SdkPackage nav_descriptor = {.abi_hash = sdk_abi_hash,
                                   .catalog_hash = nav_catalog_hash,
                                   .component_count = nav_kind_count,
                                   .components = nav_components,
                                   .function_count = nav_call_total,
                                   .functions = nav_calls,
                                   .text_count = nav_text_total,
                                   .texts = nav_texts};

const SdkPackage *nav_package(void) {
    return &nav_descriptor;
}

uint32_t nav_choice(SdkNode node, uint32_t slot, uint32_t count) {
    int32_t value = sdk_number(node, slot);
    uint32_t result = 0;
    int32_t probe = 1;
    for (uint32_t i = 0; i < count; i++) {
        result = probe == value ? i : result;
        probe++;
    }
    return result;
}

uint32_t nav_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t nav_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t nav_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / nav_halves : 0;
}

uint32_t nav_stack_word(uint32_t axis, uint32_t justify, uint32_t align) {
    return axis << sdk_stack_axis_shift | justify << sdk_stack_justify_shift | align << sdk_stack_align_shift |
           sdk_token_gap << sdk_stack_gap_shift;
}
