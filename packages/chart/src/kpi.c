#include "parts.h"

static const uint32_t kpi_width = 240;
static const uint32_t spark_height = 32;
static const uint32_t delta_gap = 8;
static const uint32_t arrow_size = 5;
static const uint32_t delta_decimals = 1;
static const int32_t usual_figure = 9999999;

static const uint32_t rising = 1;
static const uint32_t falling = 3;

static uint32_t kpi_format(SdkNode node) {
    uint32_t decimals = chart_format(node, chart_kpi_decimals);
    int32_t choice = sdk_number(node, chart_kpi_format);
    uint32_t extra = choice == chart_kpi_format_compact ? sdk_format_compact : (choice == chart_kpi_format_percent ? sdk_format_percent : 0);
    return decimals | extra;
}

static uint32_t delta_width(SdkNode node) {
    int32_t delta = sdk_number(node, chart_kpi_delta);
    if (delta == 0) {
        return 0;
    }
    SdkSize text = sdk_value_size(delta > 0 ? delta : -delta, delta_decimals | sdk_format_percent, sdk_style_caption);
    return delta_gap + arrow_size * chart_halves + delta_gap / chart_halves + sdk_width(text);
}

static uint32_t inner_of(uint32_t width) {
    return width - chart_less(sdk_token(sdk_token_card_padding) * chart_halves, width);
}

static uint32_t figure_width(SdkNode node, uint32_t format, uint32_t style) {
    return sdk_width(sdk_value_size(sdk_number(node, chart_kpi_value), format, style));
}

static uint32_t figure_style(SdkNode node, uint32_t width) {
    uint32_t format = kpi_format(node);
    uint32_t room = sdk_width(sdk_value_size(usual_figure, format, sdk_style_title));
    uint32_t wanted = figure_width(node, format, sdk_style_title);
    return chart_more(wanted, room) > inner_of(width) ? sdk_style_strong : sdk_style_title;
}

static uint32_t fitted_format(SdkNode node, uint32_t width) {
    uint32_t format = kpi_format(node);
    return figure_width(node, format, sdk_style_strong) > inner_of(width) ? format | sdk_format_compact : format;
}

static uint32_t label_height(SdkNode node, uint32_t width) {
    uint32_t wrapped = sdk_height(sdk_text_size(node, chart_kpi_label, sdk_style_caption, inner_of(width)));
    return wrapped > chart_caption_line() ? wrapped : chart_caption_line();
}

static bool delta_below(SdkNode node, uint32_t width) {
    return figure_width(node, fitted_format(node, width), figure_style(node, width)) + delta_width(node) > inner_of(width);
}

SdkSize chart_kpi_measure(SdkNode node, SdkSize max) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t spark = sdk_list_count(node, chart_kpi_trend) > 1 ? spark_height + padding / chart_halves : 0;
    uint32_t width = sdk_width(max) > 0 && sdk_width(max) < sdk_pack_mask ? sdk_width(max) : kpi_width;
    uint32_t figure = sdk_height(sdk_value_size(0, 0, figure_style(node, width)));
    uint32_t below = delta_below(node, width) ? chart_caption_line() : 0;
    return sdk_size(width, padding * chart_halves + label_height(node, width) + figure + below + spark);
}

static void delta_mark(SdkNode node, SdkPoint point, uint32_t line) {
    int32_t delta = sdk_number(node, chart_kpi_delta);
    if (delta == 0) {
        return;
    }
    uint32_t left = sdk_left(point) * chart_quarter;
    uint32_t middle = (sdk_top(point) + line / chart_halves) * chart_quarter;
    uint32_t reach = arrow_size * chart_quarter;
    uint32_t tip = delta > 0 ? middle - reach : middle + reach;
    uint32_t base = delta > 0 ? middle + reach : middle - reach;
    uint32_t first = sdk_path_point(sdk_point(left, base));
    sdk_path_point(sdk_point(left + reach, tip));
    sdk_path_point(sdk_point(left + reach * chart_halves, base));
    sdk_fill(first, chart_halves + 1, chart_colour(delta > 0 ? rising : falling));
    int32_t size = delta > 0 ? delta : -delta;
    uint32_t text_top = sdk_top(point) + (line - chart_less(chart_caption_line(), line)) / chart_halves;
    uint32_t text_left = sdk_left(point) + arrow_size * chart_halves + delta_gap / chart_halves;
    sdk_value_draw(size, delta_decimals | sdk_format_percent, sdk_point(text_left, text_top), sdk_style_caption);
}

static ChartScale trend_range(SdkNode node, uint32_t count) {
    int32_t lowest = chart_bounded(sdk_list_value(node, chart_kpi_trend, 0));
    int32_t highest = lowest;
    for (uint32_t index = 1; index < count; index++) {
        int32_t value = chart_bounded(sdk_list_value(node, chart_kpi_trend, index));
        lowest = value < lowest ? value : lowest;
        highest = value > highest ? value : highest;
    }
    ChartScale range = {lowest, highest > lowest ? highest : lowest + 1, 1};
    return range;
}

static void sparkline(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t count = sdk_list_count(node, chart_kpi_trend);
    ChartPlot plot = {sdk_left(point), sdk_top(point), width, spark_height, count, 0, trend_range(node, count)};
    uint32_t first = sdk_path_none;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t left = plot.left * chart_quarter + width * chart_quarter * index / chart_more(count - 1, 1);
        uint32_t added = sdk_path_point(sdk_point(left, chart_value_top(&plot, sdk_list_value(node, chart_kpi_trend, index))));
        first = index == 0 ? added : first;
    }
    uint32_t colour = chart_colour(0);
    sdk_area(first, count, (plot.top + spark_height) * chart_quarter | chart_area_fade << sdk_area_fade_shift, chart_faded(colour, chart_area_alpha));
    sdk_stroke(first, count, colour, chart_pen / chart_halves | sdk_join_round << sdk_pen_join_shift | sdk_cap_round << sdk_pen_cap_shift);
}

static uint32_t place_delta(SdkNode node, SdkPoint point, SdkSize figure, uint32_t width) {
    if (!delta_below(node, width)) {
        delta_mark(node, sdk_point(sdk_left(point) + sdk_width(figure) + delta_gap, sdk_top(point)), sdk_height(figure));
        return 0;
    }
    delta_mark(node, sdk_point(sdk_left(point), sdk_top(point) + sdk_height(figure)), chart_caption_line());
    return chart_caption_line();
}

void chart_kpi_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t left = sdk_left(point) + padding;
    uint32_t top = sdk_top(point) + padding;
    sdk_rect(point, size, sdk_box_card);
    sdk_text_draw_width(node, chart_kpi_label, sdk_point(left, top), sdk_style_caption | inner_of(sdk_width(size)) << sdk_text_width_shift);
    top += label_height(node, sdk_width(size));
    uint32_t format = fitted_format(node, sdk_width(size));
    int32_t value = sdk_number(node, chart_kpi_value);
    uint32_t style = figure_style(node, sdk_width(size));
    SdkSize figure = sdk_value_size(value, format, style);
    sdk_value_draw(value, format, sdk_point(left, top), style);
    top += place_delta(node, sdk_point(left, top), figure, sdk_width(size));
    uint32_t inner = inner_of(sdk_width(size));
    if (sdk_list_count(node, chart_kpi_trend) > 1) {
        sparkline(node, sdk_point(left, top + sdk_height(figure) + padding / chart_halves), inner);
    }
    chart_expose_kpi(node, chart_format(node, chart_kpi_decimals), value, sdk_number(node, chart_kpi_delta));
}
