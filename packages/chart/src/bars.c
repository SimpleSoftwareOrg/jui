#include "parts.h"

static const uint32_t bar_gap = 2;

typedef struct {
    uint32_t left;
    uint32_t right;
    int32_t from;
    int32_t upto;
} BarSpan;

static BarSpan bar_span(SdkNode node, uint32_t index, uint32_t series, const ChartPlot *plot) {
    uint32_t count = sdk_child_count(node);
    uint32_t band = plot->width * chart_quarter / chart_more(plot->count, 1);
    uint32_t inner = band * chart_band_share / chart_percent;
    uint32_t left = chart_band_centre(plot, index) - inner / chart_halves;
    int32_t value = chart_bounded(sdk_list_value(sdk_child(node, series), chart_series_values, index));
    if (sdk_number(node, chart_bar_chart_stacked) != 0) {
        int32_t below = chart_stack(node, index, series);
        BarSpan span = {left, left + inner, below, chart_bounded(below + value)};
        return span;
    }
    uint32_t share = inner / chart_more(count, 1);
    uint32_t gap = count > 1 ? chart_less(bar_gap * chart_quarter, share / chart_halves) : 0;
    BarSpan span = {left + share * series, left + share * (series + 1) - gap, 0, value};
    return span;
}

static void one_bar(SdkNode node, uint32_t index, uint32_t series, const ChartPlot *plot) {
    BarSpan span = bar_span(node, index, series, plot);
    uint32_t start = chart_value_top(plot, span.from);
    uint32_t end = chart_value_top(plot, span.upto);
    if (start == end) {
        return;
    }
    SdkPoint corner = sdk_point(span.left, chart_less(start, end));
    SdkPoint far = sdk_point(span.right, chart_more(start, end));
    chart_block(corner, far, chart_series_colour(sdk_child(node, series), series));
}

void chart_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    ChartFrame frame = chart_frame_of(node, point, size);
    ChartPlot plot = chart_plot_of(&frame, chart_kind_scale(node));
    chart_legend(node, point, sdk_width(size));
    chart_value_axis(&plot);
    chart_category_axis(node, chart_bar_chart_labels, &plot);
    for (uint32_t index = 0; index < plot.count; index++) {
        for (uint32_t series = 0; series < sdk_child_count(node); series++) {
            one_bar(node, index, series, &plot);
        }
    }
    chart_tooltip(node, &plot);
    chart_expose_series(node, chart_bar_chart_decimals);
}
