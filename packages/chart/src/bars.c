#include "parts.h"

static const uint32_t bar_gap = 2;
static const uint32_t zero_thickness = 2;

typedef struct {
    uint32_t left;
    uint32_t right;
    int64_t from;
    int64_t upto;
} BarSpan;

static bool stacked(SdkNode node) {
    return sdk_number(node, chart_bar_chart_stacked) != 0;
}

static BarSpan bar_span(SdkNode node, uint32_t index, uint32_t series, const ChartPlot *plot) {
    uint32_t count = sdk_child_count(node);
    uint32_t band = plot->width * chart_quarter / chart_more(plot->count, 1);
    uint32_t inner = band * chart_band_share / chart_percent;
    uint32_t left = chart_band_centre(plot, index) - inner / chart_halves;
    int64_t value = chart_known(sdk_child(node, series), chart_series_values, index);
    if (stacked(node)) {
        int64_t below = chart_stack(node, index, series);
        BarSpan span = {left, left + inner, below, chart_sum(below, value)};
        return span;
    }
    uint32_t share = inner / chart_more(count, 1);
    uint32_t gap = count > 1 ? chart_less(bar_gap * chart_quarter, share / chart_halves) : 0;
    BarSpan span = {left + share * series, left + share * (series + 1) - gap, 0, value};
    return span;
}

static void zero_line(SdkNode node, uint32_t index, uint32_t series, const ChartPlot *plot) {
    bool standing = series > 0 || chart_stack(node, index, sdk_child_count(node)) != 0;
    if (index >= sdk_list_count(sdk_child(node, series), chart_series_values) || chart_unknown(sdk_child(node, series), index)) {
        return;
    }
    if (stacked(node) && standing) {
        return;
    }
    BarSpan span = bar_span(node, index, series, plot);
    uint32_t foot = chart_value_top(plot, 0);
    SdkPoint corner = sdk_point(span.left, foot - chart_less(zero_thickness * chart_quarter, foot));
    chart_block(corner, sdk_point(span.right, foot), chart_series_colour(sdk_child(node, series), series));
}

static void one_bar(SdkNode node, uint32_t index, uint32_t series, const ChartPlot *plot) {
    BarSpan span = bar_span(node, index, series, plot);
    uint32_t start = chart_value_top(plot, span.from);
    uint32_t end = chart_value_top(plot, span.upto);
    if (start == end) {
        zero_line(node, index, series, plot);
        return;
    }
    SdkPoint corner = sdk_point(span.left, chart_less(start, end));
    SdkPoint far = sdk_point(span.right, chart_more(start, end));
    chart_block(corner, far, chart_series_colour(sdk_child(node, series), series));
}

static void unknown_bars(SdkNode node, uint32_t index, const ChartPlot *plot) {
    uint32_t count = sdk_child_count(node);
    uint32_t unknown = chart_unknown_count(node, index);
    if (unknown == 0) {
        return;
    }
    if (unknown == count || stacked(node)) {
        BarSpan first = bar_span(node, index, 0, plot);
        BarSpan last = bar_span(node, index, count - 1, plot);
        int64_t top = stacked(node) ? chart_stack(node, index, count) : 0;
        chart_unknown_mark(node, first.left, last.right, chart_value_top(plot, top > 0 ? top : 0));
        return;
    }
    for (uint32_t series = 0; series < count; series++) {
        if (chart_unknown(sdk_child(node, series), index)) {
            BarSpan span = bar_span(node, index, series, plot);
            chart_unknown_mark(node, span.left, span.right, chart_value_top(plot, 0));
        }
    }
}

static void bars(SdkNode node, const ChartPlot *plot) {
    bool known = !chart_nothing_known(node);
    for (uint32_t index = 0; index < plot->count && known; index++) {
        for (uint32_t series = 0; series < sdk_child_count(node); series++) {
            one_bar(node, index, series, plot);
        }
        unknown_bars(node, index, plot);
    }
}

static void band_mark(const ChartPlot *plot, uint32_t chosen) {
    if (chosen == 0) {
        return;
    }
    uint32_t left = plot->left * chart_quarter;
    uint32_t width = plot->width * chart_quarter;
    SdkPoint corner = sdk_point(left + width * (chosen - 1) / plot->count, plot->top * chart_quarter);
    SdkPoint far = sdk_point(left + width * chosen / plot->count, (plot->top + plot->height) * chart_quarter);
    chart_block(corner, far, sdk_token(sdk_token_color_fill_hover));
}

void chart_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    chart_follow(node);
    ChartFrame frame = chart_frame_of(node, point, size);
    ChartPlot plot = chart_plot_of(&frame, chart_kind_scale(node));
    chart_legend(node, point, sdk_width(size));
    chart_axis_known(node, &plot);
    chart_category_axis(node, chart_bar_chart_labels, &plot);
    band_mark(&plot, chart_mark_aside(node, plot.count, chart_shown(node, &plot)));
    band_mark(&plot, chart_shown(node, &plot));
    bars(node, &plot);
    chart_tooltip(&frame, &plot);
    chart_expose_series(node, chart_bar_chart_decimals);
}
