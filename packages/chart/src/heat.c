#include "parts.h"

static const uint32_t heat_gap = 6;
static const uint32_t cell_gap = 1;
static const uint32_t channel_bits = 8;
static const uint32_t channels = 4;
static const uint32_t channel_mask = 255;


static uint32_t blend(uint32_t weight) {
    uint32_t ramp_low = sdk_token(sdk_token_color_sequential_low);
    uint32_t ramp_high = sdk_token(sdk_token_color_sequential_high);
    uint32_t colour = 0;
    for (uint32_t channel = 0; channel < channels; channel++) {
        uint32_t shift = channel * channel_bits;
        uint32_t low = ramp_low >> shift & channel_mask;
        uint32_t high = ramp_high >> shift & channel_mask;
        uint32_t mixed = (low * (channel_mask - weight) + high * weight) / channel_mask;
        colour |= mixed << shift;
    }
    return colour;
}

static uint32_t weight_of(const ChartScale *range, int32_t value) {
    return channel_mask - chart_offset(range, value, channel_mask);
}

static ChartScale value_range(SdkNode node, uint32_t count) {
    int32_t lowest = count > 0 ? chart_bounded(sdk_list_value(node, chart_heat_map_values, 0)) : 0;
    int32_t highest = lowest;
    for (uint32_t index = 1; index < count; index++) {
        int32_t value = chart_bounded(sdk_list_value(node, chart_heat_map_values, index));
        lowest = value < lowest ? value : lowest;
        highest = value > highest ? value : highest;
    }
    ChartScale range = {lowest, highest > lowest ? highest : lowest + 1, 1};
    return range;
}

static uint32_t row_labels(SdkNode node, uint32_t rows) {
    uint32_t widest = 0;
    for (uint32_t row = 0; row < rows; row++) {
        widest = chart_more(widest, sdk_width(sdk_item_size(node, sdk_point(chart_heat_map_row_labels, row), sdk_style_caption)));
    }
    return widest > 0 ? widest + heat_gap : 0;
}

static void cells(SdkNode node, const ChartPlot *plot, uint32_t columns) {
    uint32_t count = sdk_list_count(node, chart_heat_map_values);
    ChartScale range = value_range(node, count);
    uint32_t rows = chart_more((count + columns - 1) / columns, 1);
    uint32_t gap = cell_gap * chart_quarter;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t left = plot->left * chart_quarter + plot->width * chart_quarter * (index % columns) / columns;
        uint32_t right = plot->left * chart_quarter + plot->width * chart_quarter * (index % columns + 1) / columns;
        uint32_t top = plot->top * chart_quarter + plot->height * chart_quarter * (index / columns) / rows;
        uint32_t bottom = plot->top * chart_quarter + plot->height * chart_quarter * (index / columns + 1) / rows;
        uint32_t colour = blend(weight_of(&range, sdk_list_value(node, chart_heat_map_values, index)));
        chart_block(sdk_point(left, top), sdk_point(right - chart_less(gap, right - left), bottom - chart_less(gap, bottom - top)), colour);
    }
}

static void left_labels(SdkNode node, const ChartPlot *plot, uint32_t rows, uint32_t from) {
    uint32_t line = chart_caption_line();
    for (uint32_t row = 0; row < rows; row++) {
        uint32_t middle = plot->top + plot->height * (row * chart_halves + 1) / (rows * chart_halves);
        SdkPoint text = sdk_point(from, middle - chart_less(line / chart_halves, middle));
        sdk_item_draw(node, sdk_point(chart_heat_map_row_labels, row), text, sdk_style_caption);
    }
}

void chart_heat_paint(SdkNode node, SdkPoint point, SdkSize size) {
    int32_t wanted = sdk_number(node, chart_heat_map_columns);
    uint32_t columns = wanted > 0 ? (uint32_t)wanted : 1;
    uint32_t count = sdk_list_count(node, chart_heat_map_values);
    uint32_t rows = chart_more((count + columns - 1) / columns, 1);
    uint32_t labels = row_labels(node, rows);
    uint32_t below = sdk_list_count(node, chart_heat_map_column_labels) > 0 ? chart_caption_line() + heat_gap : 0;
    ChartPlot plot = {sdk_left(point) + labels, sdk_top(point), sdk_width(size) - chart_less(labels, sdk_width(size)),
                      sdk_height(size) - chart_less(below, sdk_height(size)), columns, 0, {0, 1, 1}};
    cells(node, &plot, columns);
    left_labels(node, &plot, rows, sdk_left(point));
    chart_category_axis(node, chart_heat_map_column_labels, &plot);
    chart_expose_heat(node);
}
