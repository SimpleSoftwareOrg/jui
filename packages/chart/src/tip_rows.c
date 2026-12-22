#include "parts.h"

enum {
    pie_rows = 2,
    scatter_rows = 3,
    heat_rows = 1
};

bool chart_has_value(SdkNode series, uint32_t index) {
    return index < sdk_list_count(series, chart_series_values);
}

bool chart_named(SdkNode node, uint32_t slot, uint32_t index) {
    return slot < sdk_slot_count && index < sdk_list_count(node, slot);
}

uint32_t chart_label(uint32_t slot, uint32_t index) {
    return sdk_option(slot, index, sdk_option_label);
}

uint32_t chart_tip_rows(SdkNode node) {
    switch (sdk_kind(node)) {
    case chart_pie_chart: return pie_rows;
    case chart_scatter_chart: return scatter_rows;
    case chart_heat_map: return heat_rows;
    default: return sdk_child_count(node);
    }
}

uint32_t chart_tip_heading(SdkNode node, uint32_t mark) {
    uint32_t kind = sdk_kind(node);
    uint32_t slot = chart_frame_of(node, 0, 0).labels;
    uint32_t index = mark;
    if (kind == chart_heat_map) {
        slot = chart_heat_map_row_labels;
        index = mark / chart_heat_columns(node);
    }
    return kind != chart_pie_chart && chart_named(node, slot, index) ? chart_label(slot, index) : sdk_slot_count;
}

static ChartTipRow series_row(SdkNode node, uint32_t mark, uint32_t order) {
    SdkNode series = sdk_child(node, order);
    ChartTipRow row = {.node = series, .name = chart_series_label, .colour = chart_series_colour(series, order), .figure = true};
    row.value = sdk_list_value(series, chart_series_values, mark);
    row.format = chart_frame_of(node, 0, 0).decimals;
    row.present = chart_has_value(series, mark);
    return row;
}

ChartTipRow chart_tip_row(SdkNode node, uint32_t mark, uint32_t order) {
    switch (sdk_kind(node)) {
    case chart_pie_chart: return chart_pie_row(node, mark, order);
    case chart_scatter_chart: return chart_scatter_row(node, mark, order);
    case chart_heat_map: return chart_heat_row(node, mark);
    default: return series_row(node, mark, order);
    }
}
