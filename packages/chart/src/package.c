#include "parts.h"

static const SdkComponent chart_components[chart_kind_count] = {
    [chart_series] = {0, chart_none, chart_nothing, 0, 0},
    [chart_line_chart] = {0, chart_measure, chart_line_paint, chart_event, 0},
    [chart_bar_chart] = {0, chart_measure, chart_bar_paint, chart_event, 0},
    [chart_pie_chart] = {0, chart_pie_measure, chart_pie_paint, chart_pie_event, 0},
    [chart_scatter_chart] = {0, chart_measure, chart_scatter_paint, chart_scatter_event, 0},
    [chart_heat_map] = {0, chart_measure, chart_heat_paint, chart_heat_event, 0},
    [chart_kpi] = {0, chart_kpi_measure, chart_kpi_paint, 0, 0},
};

const SdkPackage chart_descriptor = {
    .abi_hash = sdk_abi_hash, .catalog_hash = chart_catalog_hash, .component_count = chart_kind_count, .components = chart_components};

static const uint8_t label_slots[chart_kind_count] = {
    [chart_series] = sdk_slot_count,
    [chart_line_chart] = chart_line_chart_labels,
    [chart_bar_chart] = chart_bar_chart_labels,
    [chart_pie_chart] = chart_pie_chart_labels,
    [chart_scatter_chart] = sdk_slot_count,
    [chart_heat_map] = chart_heat_map_column_labels,
    [chart_kpi] = sdk_slot_count,
};

static const uint8_t decimal_slots[chart_kind_count] = {
    [chart_series] = sdk_slot_count,
    [chart_line_chart] = chart_line_chart_decimals,
    [chart_bar_chart] = chart_bar_chart_decimals,
    [chart_pie_chart] = chart_pie_chart_decimals,
    [chart_scatter_chart] = chart_scatter_chart_decimals,
    [chart_heat_map] = chart_heat_map_decimals,
    [chart_kpi] = chart_kpi_decimals,
};

static const uint8_t height_slots[chart_kind_count] = {
    [chart_line_chart] = chart_line_chart_height,
    [chart_bar_chart] = chart_bar_chart_height,
    [chart_pie_chart] = chart_pie_chart_height,
    [chart_scatter_chart] = chart_scatter_chart_height,
    [chart_heat_map] = chart_heat_map_height,
};

const SdkPackage *chart_package(void) {
    return &chart_descriptor;
}

uint32_t chart_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t chart_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t chart_format(SdkNode node, uint32_t slot) {
    int32_t decimals = sdk_number(node, slot);
    return decimals > 0 ? chart_less((uint32_t)decimals, sdk_format_decimals_mask) : 0;
}

SdkSize chart_measure(SdkNode node, SdkSize max) {
    uint32_t kind = sdk_kind(node);
    int32_t height = kind < chart_kind_count ? sdk_number(node, height_slots[kind]) : 0;
    uint32_t width = sdk_width(max) > 0 && sdk_width(max) < sdk_pack_mask ? sdk_width(max) : chart_default_width;
    uint32_t tall = height > 0 ? (uint32_t)height : chart_default_height;
    return sdk_size(width, chart_less(tall, sdk_height(max) > 0 ? sdk_height(max) : tall));
}

ChartFrame chart_frame_of(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t kind = sdk_kind(node) < chart_kind_count ? sdk_kind(node) : chart_series;
    ChartFrame frame = {node, point, size, label_slots[kind], chart_format(node, decimal_slots[kind])};
    return frame;
}

void chart_nothing(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(node, point, size);
}

SdkSize chart_none(SdkNode node, SdkSize max) {
    return node == sdk_node_none ? max : 0;
}
