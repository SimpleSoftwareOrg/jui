#include "parts.h"

static const uint32_t kpi_width = 240;
static const uint32_t spark_height = 32;
static const uint32_t delta_gap = 8;
static const uint32_t arrow_size = 5;
static const uint32_t delta_decimals = 1;
static const uint32_t arrow_room = 14;
static const int32_t usual_figure = 9999999;
static const int32_t usual_short = 888888;
static const int32_t usual_change = 888;
static const int64_t decimal_base = 10;
static const int64_t thousand = 1000;
static const uint32_t compact_steps = 4;

uint32_t chart_kpi_exact(SdkNode node) {
    uint32_t percent = sdk_number(node, chart_kpi_format) == chart_kpi_format_percent ? sdk_format_percent : 0;
    return chart_format(node, chart_kpi_decimals) | percent;
}

static uint32_t kpi_format(SdkNode node) {
    return chart_kpi_exact(node) | (sdk_number(node, chart_kpi_format) == chart_kpi_format_compact ? sdk_format_compact : 0);
}

uint32_t chart_kpi_change(SdkNode node) {
    return sdk_figure(node, chart_kpi_delta, 0, delta_decimals | sdk_format_percent | sdk_format_unsigned);
}

bool chart_kpi_compared(SdkNode node) {
    return sdk_text_length(node, chart_kpi_delta) > 0;
}

static uint32_t arrow_width(SdkNode node) {
    return sdk_number(node, chart_kpi_delta) != 0 ? arrow_room : 0;
}

static uint32_t delta_width(SdkNode node) {
    if (!chart_kpi_compared(node)) {
        return 0;
    }
    return arrow_width(node) + sdk_width(sdk_text_size(node, chart_kpi_change(node), sdk_style_caption, sdk_pack_mask));
}

static uint32_t figure_width(SdkNode node, uint32_t format, uint32_t style) {
    return sdk_width(sdk_text_size(node, sdk_figure(node, chart_kpi_value, 0, format), style, sdk_pack_mask));
}

static uint32_t side_of(uint32_t width) {
    uint32_t figure = sdk_width(sdk_value_size(usual_short, sdk_format_compact, sdk_style_strong));
    uint32_t change = arrow_room + sdk_width(sdk_value_size(usual_change, delta_decimals | sdk_format_percent, sdk_style_caption));
    uint32_t padding = sdk_token(sdk_token_card_padding);
    return chart_more(figure, change) + padding * chart_halves > width ? sdk_token(sdk_token_gap) : padding;
}

static uint32_t inner_of(uint32_t width) {
    return width - chart_less(side_of(width) * chart_halves, width);
}

static int64_t whole_thousands(SdkNode node) {
    int64_t value = sdk_number_wide(node, chart_kpi_value);
    int64_t unit = 1;
    for (uint32_t i = 0; i < chart_format(node, chart_kpi_decimals); i++) {
        unit *= decimal_base;
    }
    for (uint32_t i = 0; i < compact_steps && value / unit / thousand != 0; i++) {
        unit *= thousand;
    }
    return value - value % unit;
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
    return figure_width(node, fitted_format(node, width), figure_style(node, width)) + delta_gap + delta_width(node) > inner_of(width);
}

SdkSize chart_kpi_measure(SdkNode node, SdkSize max) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t spark = sdk_list_count(node, chart_kpi_trend) > 1 ? spark_height + padding / chart_halves : 0;
    uint32_t width = sdk_width(max) > 0 && sdk_width(max) < sdk_pack_mask ? sdk_width(max) : kpi_width;
    uint32_t figure = sdk_height(sdk_value_size(0, 0, figure_style(node, width)));
    uint32_t below = delta_below(node, width) ? chart_caption_line() : 0;
    return sdk_size(width, padding * chart_halves + label_height(node, width) + figure + below + spark);
}

static void delta_arrow(SdkNode node, SdkPoint point, uint32_t line) {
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
    (void)sdk_path_point(sdk_point(left + reach, tip));
    (void)sdk_path_point(sdk_point(left + reach * chart_halves, base));
    sdk_fill(first, chart_halves + 1, chart_colour(delta > 0 ? chart_place_green : chart_place_red));
}

static void short_delta(SdkNode node, SdkPoint point, uint32_t line, uint32_t inner) {
    int64_t whole = sdk_number(node, chart_kpi_delta) / decimal_base;
    uint32_t format = sdk_format_percent | sdk_format_compact;
    uint32_t arrow = arrow_width(node);
    if (arrow + sdk_width(sdk_value_size(whole, format | sdk_format_unsigned, sdk_style_caption)) > inner) {
        sdk_value_draw(whole, format, point, sdk_style_caption);
        return;
    }
    delta_arrow(node, point, line);
    sdk_value_draw(whole, format | sdk_format_unsigned, sdk_point(sdk_left(point) + arrow, sdk_top(point)), sdk_style_caption);
}

static void delta_mark(SdkNode node, SdkPoint point, uint32_t line, uint32_t inner) {
    if (!chart_kpi_compared(node)) {
        return;
    }
    if (delta_width(node) > inner) {
        short_delta(node, point, line, inner);
        return;
    }
    delta_arrow(node, point, line);
    uint32_t text_top = sdk_top(point) + (line - chart_less(chart_caption_line(), line)) / chart_halves;
    uint32_t text_left = sdk_left(point) + arrow_width(node);
    sdk_text_draw_width(node, chart_kpi_change(node), sdk_point(text_left, text_top), sdk_style_caption | sdk_text_one_line | sdk_text_uncut);
}

static ChartScale trend_range(SdkNode node) {
    ChartScale range = chart_list_range(node, chart_kpi_trend);
    range.high = range.high > range.low ? range.high : range.low + 1;
    return range;
}

static void sparkline(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t count = sdk_list_count(node, chart_kpi_trend);
    ChartPlot plot = {sdk_left(point), sdk_top(point), width, spark_height, count, 0, trend_range(node)};
    uint32_t first = sdk_path_none;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t left = plot.left * chart_quarter + width * chart_quarter * index / chart_more(count - 1, 1);
        uint32_t added = sdk_path_point(sdk_point(left, chart_value_top(&plot, sdk_list_wide(node, chart_kpi_trend, index))));
        first = index == 0 ? added : first;
    }
    uint32_t colour = chart_colour(chart_place_blue);
    sdk_area(first, count, (plot.top + spark_height) * chart_quarter | chart_area_fade << sdk_area_fade_shift, chart_faded(colour, chart_area_alpha));
    sdk_stroke(first, count, colour, chart_pen / chart_halves | sdk_join_round << sdk_pen_join_shift | sdk_cap_round << sdk_pen_cap_shift);
}

static uint32_t place_delta(SdkNode node, SdkPoint point, SdkSize figure, uint32_t width) {
    uint32_t inner = inner_of(width);
    if (!delta_below(node, width)) {
        delta_mark(node, sdk_point(sdk_left(point) + sdk_width(figure) + delta_gap, sdk_top(point)), sdk_height(figure), inner);
        return 0;
    }
    delta_mark(node, sdk_point(sdk_left(point), sdk_top(point) + sdk_height(figure)), chart_caption_line(), inner);
    return chart_caption_line();
}

static SdkSize draw_figure(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t inner = inner_of(width);
    uint32_t format = fitted_format(node, width);
    uint32_t style = figure_style(node, width);
    uint32_t value = sdk_figure(node, chart_kpi_value, 0, format);
    SdkSize figure = sdk_text_size(node, value, style, sdk_pack_mask);
    if (sdk_width(figure) > inner) {
        int64_t whole = whole_thousands(node);
        bool small = sdk_width(sdk_value_size(whole, format, style)) > inner;
        sdk_value_draw(whole, format, point, small ? sdk_style_caption : style);
    } else {
        sdk_text_draw_width(node, value, point, style | sdk_text_one_line | sdk_text_uncut);
    }
    return figure;
}

void chart_kpi_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t width = sdk_width(size);
    uint32_t left = sdk_left(point) + side_of(width);
    uint32_t top = sdk_top(point) + padding;
    uint32_t inner = inner_of(width);
    sdk_rect(point, size, sdk_box_card);
    sdk_text_draw_width(node, chart_kpi_label, sdk_point(left, top), sdk_style_caption | inner << sdk_text_width_shift);
    top += label_height(node, width);
    SdkSize figure = draw_figure(node, sdk_point(left, top), width);
    top += place_delta(node, sdk_point(left, top), figure, width);
    if (sdk_list_count(node, chart_kpi_trend) > 1) {
        sparkline(node, sdk_point(left, top + sdk_height(figure) + padding / chart_halves), inner);
    }
    chart_expose_kpi(node);
}
