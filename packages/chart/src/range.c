#include "parts.h"

uint32_t chart_categories(SdkNode node) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < sdk_child_count(node); index++) {
        count = chart_more(count, sdk_list_count(sdk_child(node, index), chart_series_values));
    }
    return count;
}

int64_t chart_stack(SdkNode node, uint32_t index, uint32_t series) {
    int64_t total = 0;
    for (uint32_t child = 0; child < series && child < sdk_child_count(node); child++) {
        total = chart_sum(total, chart_known(sdk_child(node, child), chart_series_values, index));
    }
    return total;
}

static void widen(int64_t value, int64_t *lowest, int64_t *highest) {
    *lowest = value < *lowest ? value : *lowest;
    *highest = value > *highest ? value : *highest;
}

ChartScale chart_kind_scale(SdkNode node) {
    if (sdk_kind(node) == chart_bar_chart) {
        ChartScale data = chart_series_scale(node, sdk_number(node, chart_bar_chart_stacked) != 0);
        int64_t highest = sdk_number_wide(node, chart_bar_chart_max);
        return chart_scale_of(data.low, highest > data.high ? highest : data.high);
    }
    ChartScale data = chart_series_scale(node, false);
    int64_t lowest = sdk_number_wide(node, chart_line_chart_min);
    int64_t highest = sdk_number_wide(node, chart_line_chart_max);
    return chart_scale_of(lowest < data.low ? lowest : data.low, highest > data.high ? highest : data.high);
}

ChartScale chart_series_scale(SdkNode node, bool stacked) {
    int64_t lowest = 0;
    int64_t highest = 0;
    uint32_t count = chart_categories(node);
    uint32_t series = sdk_child_count(node);
    for (uint32_t index = 0; index < count; index++) {
        for (uint32_t child = 0; child < series && !stacked; child++) {
            widen(chart_known(sdk_child(node, child), chart_series_values, index), &lowest, &highest);
        }
        if (stacked) {
            widen(chart_stack(node, index, series), &lowest, &highest);
        }
    }
    return chart_scale_of(lowest, highest);
}

static uint32_t first_known(SdkNode node, uint32_t count) {
    uint32_t first = 0;
    while (first + 1 < count && chart_unknown(node, first)) {
        first++;
    }
    return first;
}

ChartEnds chart_ends(SdkNode node, uint32_t slot) {
    uint32_t count = sdk_list_count(node, slot);
    uint32_t first = first_known(node, count);
    ChartEnds ends = {first, first};
    int64_t lowest = sdk_list_wide(node, slot, ends.low);
    int64_t highest = lowest;
    for (uint32_t index = ends.low + 1; index < count; index++) {
        if (chart_unknown(node, index)) {
            continue;
        }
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
    ChartScale range = {sdk_list_wide(node, slot, ends.low), sdk_list_wide(node, slot, ends.high), 1};
    return range;
}
