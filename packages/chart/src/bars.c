#include "parts.h"

static const uint32_t bar_gap = 2;
static const uint32_t least_thickness = 2;

typedef struct {
    uint32_t left;
    uint32_t right;
    uint32_t start;
    uint32_t end;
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
        BarSpan span = {left, left + inner, chart_value_top(plot, below), chart_value_top(plot, chart_sum(below, value))};
        return span;
    }
    uint32_t share = inner / chart_more(count, 1);
    uint32_t gap = count > 1 ? chart_less(bar_gap * chart_quarter, share / chart_halves) : 0;
    BarSpan span = {left + share * series, left + share * (series + 1) - gap, chart_value_top(plot, 0), chart_value_top(plot, value)};
    return span;
}

static bool is_zero(SdkNode node, uint32_t index, uint32_t series) {
    if (stacked(node)) {
        return series == 0 && chart_unknown_count(node, index) == 0 && chart_stack(node, index, sdk_child_count(node)) == 0;
    }
    return sdk_list_wide(sdk_child(node, series), chart_series_values, index) == 0;
}

static bool has_known(SdkNode child, uint32_t index) {
    return index < sdk_list_count(child, chart_series_values) && !chart_unknown(child, index);
}

static uint32_t seen_end(BarSpan span, bool below) {
    uint32_t least = least_thickness * chart_quarter;
    if (below) {
        return chart_more(span.end, span.start + least);
    }
    return chart_less(span.end, span.start - chart_less(least, span.start));
}

static void one_bar(SdkNode node, uint32_t index, uint32_t series, const ChartPlot *plot) {
    BarSpan span = bar_span(node, index, series, plot);
    if (!has_known(sdk_child(node, series), index)) {
        return;
    }
    if (is_zero(node, index, series)) {
        chart_zero_mark(node, span.left, span.right, span.end);
        return;
    }
    if (stacked(node) && span.start == span.end) {
        return;
    }
    if (!stacked(node)) {
        span.end = seen_end(span, chart_known(sdk_child(node, series), chart_series_values, index) < 0);
    }
    SdkPoint corner = sdk_point(span.left, chart_less(span.start, span.end));
    SdkPoint far = sdk_point(span.right, chart_more(span.start, span.end));
    chart_block(corner, far, chart_series_colour(sdk_child(node, series), series));
}

static void unknown_bars(SdkNode node, uint32_t index, const ChartPlot *plot) {
    uint32_t count = sdk_child_count(node);
    uint32_t unknown = chart_unknown_count(node, index);
    bool whole = unknown > 0 && (stacked(node) || unknown == count);
    int64_t top = stacked(node) ? chart_stack(node, index, count) : 0;
    uint32_t foot = chart_value_top(plot, top > 0 ? top : 0);
    for (uint32_t series = 0; series < (whole ? 1 : count); series++) {
        BarSpan span = bar_span(node, index, series, plot);
        uint32_t right = whole ? chart_band_centre(plot, index) * chart_halves - span.left : span.right;
        if (whole || chart_unknown(sdk_child(node, series), index)) {
            chart_unknown_mark(node, span.left, right, foot);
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
    (void)chart_legend(node, point, sdk_width(size));
    chart_axis_known(node, &plot);
    chart_category_axis(node, chart_bar_chart_labels, &plot);
    band_mark(&plot, chart_mark_aside(node, plot.count, chart_shown(node, &plot)));
    band_mark(&plot, chart_shown(node, &plot));
    bars(node, &plot);
    chart_tooltip(&frame, &plot);
    chart_expose_series(node, chart_bar_chart_decimals);
}
