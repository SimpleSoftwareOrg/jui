#include "parts.h"

static const SdkComponent table_components[table_kind_count] = {
    [table_data_grid] = {0, table_grid_measure, table_grid_paint, 0},
    [table_data_column] = {0, table_column_measure, table_column_paint, table_column_event},
    [table_data_pager] = {0, table_pager_measure, table_pager_paint, table_pager_event},
    [table_descriptions] = {0, table_details_measure, table_details_paint, 0},
    [table_description_item] = {0, table_item_measure, table_item_paint, 0},
    [table_statistic] = {0, table_figure_measure, table_figure_paint, 0},
};

static const SdkPackage table_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = table_catalog_hash, .component_count = table_kind_count, .components = table_components};

const SdkPackage *table_package(void) {
    return &table_descriptor;
}

uint32_t table_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t table_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t table_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / table_halves : 0;
}

uint32_t table_fill(SdkSize max, uint32_t fallback) {
    return sdk_width(max) < sdk_pack_mask ? sdk_width(max) : fallback;
}

void table_hide_from(SdkNode node, uint32_t first) {
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        sdk_place(sdk_child(node, i), sdk_point(table_hidden, table_hidden), 0);
    }
}

uint32_t table_row_height(void) {
    return sdk_token(sdk_token_control_height);
}
