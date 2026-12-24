#include "parts.h"

uint32_t chart_categories(SdkNode node) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < sdk_child_count(node); index++) {
        count = chart_more(count, sdk_list_count(sdk_child(node, index), chart_series_values));
    }
    return count;
}

int32_t chart_stack(SdkNode node, uint32_t index, uint32_t series) {
    int32_t total = 0;
    for (uint32_t child = 0; child < series && child < sdk_child_count(node); child++) {
        total = chart_bounded(total + chart_bounded(sdk_list_value(sdk_child(node, child), chart_series_values, index)));
    }
    return total;
}

static void widen(int32_t value, int32_t *lowest, int32_t *highest) {
    int32_t bounded = chart_bounded(value);
    *lowest = bounded < *lowest ? bounded : *lowest;
    *highest = bounded > *highest ? bounded : *highest;
}

ChartScale chart_kind_scale(SdkNode node) {
    if (sdk_kind(node) == chart_bar_chart) {
        ChartScale data = chart_series_scale(node, sdk_number(node, chart_bar_chart_stacked) != 0);
        int32_t highest = sdk_number(node, chart_bar_chart_max);
        return chart_scale_of(data.low, highest > data.high ? highest : data.high);
    }
    ChartScale data = chart_series_scale(node, false);
    int32_t lowest = sdk_number(node, chart_line_chart_min);
    int32_t highest = sdk_number(node, chart_line_chart_max);
    return chart_scale_of(lowest < data.low ? lowest : data.low, highest > data.high ? highest : data.high);
}

ChartScale chart_series_scale(SdkNode node, bool stacked) {
    int32_t lowest = 0;
    int32_t highest = 0;
    uint32_t count = chart_categories(node);
    uint32_t series = sdk_child_count(node);
    for (uint32_t index = 0; index < count; index++) {
        for (uint32_t child = 0; child < series && !stacked; child++) {
            widen(sdk_list_value(sdk_child(node, child), chart_series_values, index), &lowest, &highest);
        }
        if (stacked) {
            widen(chart_stack(node, index, series), &lowest, &highest);
        }
    }
    return chart_scale_of(lowest, highest);
}

ChartEnds chart_ends(SdkNode node, uint32_t slot) {
    ChartEnds ends = {0, 0};
    int64_t lowest = sdk_list_wide(node, slot, 0);
    int64_t highest = lowest;
    uint32_t count = sdk_list_count(node, slot);
    for (uint32_t index = 1; index < count; index++) {
        int64_t value = sdk_list_wide(node, slot, index);
        ends.low = value < lowest ? index : ends.low;
        ends.high = value > highest ? index : ends.high;
        lowest = value < lowest ? value : lowest;
        highest = value > highest ? value : highest;
    }
    return ends;
}

ChartScale chart_list_range(SdkNode node, uint32_t slot) {
    ChartEnds ends = chart_ends(node, slot);
    ChartScale range = {chart_bounded(sdk_list_value(node, slot, ends.low)), chart_bounded(sdk_list_value(node, slot, ends.high)), 1};
    return range;
}
