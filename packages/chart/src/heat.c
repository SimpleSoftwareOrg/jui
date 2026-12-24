#include "parts.h"

static const uint32_t heat_gap = 6;
static const uint32_t cell_gap = 1;
static const uint32_t channel_bits = 8;
static const uint32_t channels = 4;
static const uint32_t channel_mask = 255;
static const uint32_t key_steps = 16;
static const uint32_t key_width = 96;
static const uint32_t key_height = 8;
static const uint32_t outline = 6;

typedef struct {
    ChartPlot plot;
    uint32_t columns;
    uint32_t rows;
    uint32_t count;
} Heat;

typedef struct {
    SdkPoint corner;
    SdkPoint far;
} Cell;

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

static Cell cell_of(const Heat *heat, uint32_t index) {
    const ChartPlot *plot = &heat->plot;
    uint32_t gap = cell_gap * chart_quarter;
    uint32_t column = index % heat->columns;
    uint32_t row = index / heat->columns;
    uint32_t left = plot->left * chart_quarter + plot->width * chart_quarter * column / heat->columns;
    uint32_t right = plot->left * chart_quarter + plot->width * chart_quarter * (column + 1) / heat->columns;
    uint32_t top = plot->top * chart_quarter + plot->height * chart_quarter * row / heat->rows;
    uint32_t bottom = plot->top * chart_quarter + plot->height * chart_quarter * (row + 1) / heat->rows;
    return (Cell){sdk_point(left, top), sdk_point(right - chart_less(gap, right - left), bottom - chart_less(gap, bottom - top))};
}

static uint32_t cell_colour(SdkNode node, const ChartScale *range, uint32_t index) {
    return blend(weight_of(range, sdk_list_value(node, chart_heat_map_values, index)));
}

static void cells(SdkNode node, const Heat *heat) {
    ChartScale range = value_range(node, heat->count);
    for (uint32_t index = 0; index < heat->count; index++) {
        Cell cell = cell_of(heat, index);
        chart_block(cell.corner, cell.far, cell_colour(node, &range, index));
    }
}

static void mark_cell(SdkNode node, const Heat *heat, uint32_t mark) {
    if (mark == 0) {
        return;
    }
    ChartScale range = value_range(node, heat->count);
    Cell cell = cell_of(heat, mark - 1);
    chart_block(cell.corner, cell.far, sdk_token(sdk_token_color_text));
    SdkPoint corner = sdk_point(sdk_left(cell.corner) + outline, sdk_top(cell.corner) + outline);
    SdkPoint far = sdk_point(sdk_left(cell.far) - chart_less(outline, sdk_left(cell.far)), sdk_top(cell.far) - chart_less(outline, sdk_top(cell.far)));
    if (sdk_left(far) > sdk_left(corner) && sdk_top(far) > sdk_top(corner)) {
        chart_block(corner, far, cell_colour(node, &range, mark - 1));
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

uint32_t chart_heat_columns(SdkNode node) {
    int32_t wanted = sdk_number(node, chart_heat_map_columns);
    return wanted > 0 ? (uint32_t)wanted : 1;
}

static Heat heat_of(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t columns = chart_heat_columns(node);
    uint32_t count = sdk_list_count(node, chart_heat_map_values);
    uint32_t rows = chart_more((count + columns - 1) / columns, 1);
    uint32_t labels = row_labels(node, rows);
    uint32_t below = sdk_list_count(node, chart_heat_map_column_labels) > 0 ? chart_caption_line() + heat_gap : 0;
    uint32_t key = chart_caption_line() + heat_gap;
    ChartPlot plot = {sdk_left(point) + labels, sdk_top(point), sdk_width(size) - chart_less(labels, sdk_width(size)),
                      sdk_height(size) - chart_less(below + key, sdk_height(size)), columns, 0, {0, 1, 1}};
    return (Heat){plot, columns, rows, count};
}

static uint32_t cell_at(const Heat *heat, SdkPoint point) {
    uint32_t column = chart_less(sdk_left(point) * heat->columns / chart_more(heat->plot.width, 1), heat->columns - 1);
    uint32_t row = chart_less(sdk_top(point) * heat->rows / chart_more(heat->plot.height, 1), heat->rows - 1);
    uint32_t index = row * heat->columns + column;
    return index < chart_less(heat->count, chart_mark_cap) ? index + 1 : 0;
}

static void heat_tip(const ChartFrame *frame, const Heat *heat, uint32_t mark) {
    Cell cell = cell_of(heat, mark);
    uint32_t left = sdk_left(cell.corner) / chart_quarter;
    uint32_t half = (sdk_left(cell.far) / chart_quarter - left) / chart_halves;
    uint32_t middle = (sdk_top(cell.corner) + sdk_top(cell.far)) / (chart_halves * chart_quarter);
    SdkPoint point = frame->point;
    ChartTipPlace place = {sdk_left(point), sdk_top(point), sdk_width(frame->size), sdk_height(frame->size), left + half, half, middle};
    chart_tip(frame->node, mark, &place);
}

static void heat_marks(const ChartFrame *frame, const Heat *heat) {
    SdkNode node = frame->node;
    const ChartPlot *plot = &heat->plot;
    uint32_t count = chart_less(heat->count, chart_mark_cap);
    SdkPoint hover = sdk_hover_point(node);
    uint32_t shown = chart_mark_shown(node, count, hover == sdk_hover_none ? 0 : cell_at(heat, hover));
    chart_target(node, sdk_point(plot->left, plot->top), sdk_size(plot->width, plot->height));
    mark_cell(node, heat, chart_mark_aside(node, count, shown));
    mark_cell(node, heat, shown);
    if (shown > 0) {
        heat_tip(frame, heat, shown - 1);
    }
    chart_expose_heat(node, chart_selected(node, count));
}

void chart_heat_paint(SdkNode node, SdkPoint point, SdkSize size) {
    Heat heat = heat_of(node, point, size);
    cells(node, &heat);
    left_labels(node, &heat.plot, heat.rows, sdk_left(point));
    chart_category_axis(node, chart_heat_map_column_labels, &heat.plot);
    key_paint(node, point, size);
    ChartFrame frame = chart_frame_of(node, point, size);
    heat_marks(&frame, &heat);
}

ChartTipRow chart_heat_row(SdkNode node, uint32_t mark) {
    uint32_t column = mark % chart_heat_columns(node);
    ChartScale range = value_range(node, sdk_list_count(node, chart_heat_map_values));
    ChartTipRow row = {.node = node, .name = sdk_slot_count, .figure = true, .present = true};
    row.name = chart_named(node, chart_heat_map_column_labels, column) ? chart_label(chart_heat_map_column_labels, column) : sdk_slot_count;
    row.colour = cell_colour(node, &range, mark);
    row.value = sdk_list_value(node, chart_heat_map_values, mark);
    row.format = chart_format(node, chart_heat_map_decimals);
    return row;
}

static uint32_t moved_cell(const Heat *heat, uint32_t chosen, uint32_t key) {
    uint32_t count = chart_less(heat->count, chart_mark_cap);
    uint32_t start = chosen > 0 ? (chosen - 1) / heat->columns * heat->columns : 0;
    if (key == sdk_key_up) {
        return chosen > heat->columns ? chosen - heat->columns : chart_more(chosen, 1);
    }
    if (key == sdk_key_down) {
        return chosen > 0 && count - chosen >= heat->columns ? chosen + heat->columns : chart_more(chosen, 1);
    }
    uint32_t column = chart_moved(chosen - start, key, chart_less(heat->columns, count - start));
    return column == 0 ? 0 : start + column;
}

uint32_t chart_heat_event(SdkNode node, uint32_t kind, uint32_t argument) {
    Heat heat = heat_of(node, 0, sdk_child_size(node));
    if (heat.count == 0 || !chart_takes(kind)) {
        return 0;
    }
    if (kind == sdk_event_part) {
        return cell_at(&heat, argument);
    }
    uint32_t chosen = chart_selected(node, chart_less(heat.count, chart_mark_cap));
    uint32_t wanted = kind == sdk_event_press ? cell_at(&heat, argument) : moved_cell(&heat, chosen, argument);
    return chart_mark_event(node, kind, argument, (ChartPick){chosen, wanted});
}
