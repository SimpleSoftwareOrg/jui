#include "parts.h"

static const uint32_t heat_gap = 6;
static const uint32_t cell_gap = 1;
static const uint32_t channel_bits = 8;
static const uint32_t channels = 4;
static const uint32_t channel_mask = 255;
static const uint32_t key_steps = 16;
static const uint32_t key_width = 96;
static const uint32_t key_height = 8;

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
    ChartScale span = {range->low, range->high > range->low ? range->high : range->low + 1, 1};
    return channel_mask - chart_offset(&span, value, channel_mask);
}

static ChartScale value_range(SdkNode node, uint32_t count) {
    int32_t lowest = count > 0 ? chart_bounded(sdk_list_value(node, chart_heat_map_values, 0)) : 0;
    int32_t highest = lowest;
    for (uint32_t index = 1; index < count; index++) {
        int32_t value = chart_bounded(sdk_list_value(node, chart_heat_map_values, index));
        lowest = value < lowest ? value : lowest;
        highest = value > highest ? value : highest;
    }
    ChartScale range = {lowest, highest, 1};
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
    uint32_t height = chart_more(plot->height, 1);
    uint32_t stride = chart_more((line * rows + height - 1) / height, 1);
    for (uint32_t row = 0; row < rows; row += stride) {
        uint32_t middle = plot->top + plot->height * (row * chart_halves + 1) / (rows * chart_halves);
        SdkPoint text = sdk_point(from, middle - chart_less(line / chart_halves, middle));
        sdk_item_draw(node, sdk_point(chart_heat_map_row_labels, row), text, sdk_style_caption);
    }
}

static void key_ramp(uint32_t left, uint32_t top) {
    for (uint32_t step = 0; step < key_steps; step++) {
        uint32_t start = left * chart_quarter + key_width * chart_quarter * step / key_steps;
        uint32_t end = left * chart_quarter + key_width * chart_quarter * (step + 1) / key_steps;
        uint32_t weight = channel_mask * step / (key_steps - 1);
        chart_block(sdk_point(start, top * chart_quarter), sdk_point(end, (top + key_height) * chart_quarter), blend(weight));
    }
}

static void key_paint(SdkNode node, SdkPoint point, SdkSize size) {
    ChartScale range = value_range(node, sdk_list_count(node, chart_heat_map_values));
    uint32_t format = chart_format(node, chart_heat_map_decimals);
    uint32_t line = chart_caption_line();
    SdkSize low = sdk_value_size(range.low, format, sdk_style_caption);
    SdkSize high = sdk_value_size(range.high, format, sdk_style_caption);
    uint32_t total = sdk_width(low) + heat_gap + key_width + heat_gap + sdk_width(high);
    uint32_t left = sdk_left(point) + sdk_width(size) - chart_less(total, sdk_width(size));
    uint32_t top = sdk_top(point) + sdk_height(size) - chart_less(line, sdk_height(size));
    sdk_value_draw(range.low, format, sdk_point(left, top), sdk_style_caption);
    key_ramp(left + sdk_width(low) + heat_gap, top + chart_less(line / chart_halves, key_height / chart_halves) - key_height / chart_halves);
    sdk_value_draw(range.high, format, sdk_point(left + total - sdk_width(high), top), sdk_style_caption);
}

void chart_heat_paint(SdkNode node, SdkPoint point, SdkSize size) {
    int32_t wanted = sdk_number(node, chart_heat_map_columns);
    uint32_t columns = wanted > 0 ? (uint32_t)wanted : 1;
    uint32_t count = sdk_list_count(node, chart_heat_map_values);
    uint32_t rows = chart_more((count + columns - 1) / columns, 1);
    uint32_t labels = row_labels(node, rows);
    uint32_t below = sdk_list_count(node, chart_heat_map_column_labels) > 0 ? chart_caption_line() + heat_gap : 0;
    uint32_t key = chart_caption_line() + heat_gap;
    ChartPlot plot = {sdk_left(point) + labels, sdk_top(point), sdk_width(size) - chart_less(labels, sdk_width(size)),
                      sdk_height(size) - chart_less(below + key, sdk_height(size)), columns, 0, {0, 1, 1}};
    cells(node, &plot, columns);
    left_labels(node, &plot, rows, sdk_left(point));
    chart_category_axis(node, chart_heat_map_column_labels, &plot);
    key_paint(node, point, size);
    chart_expose_heat(node);
}
