#include "parts.h"

static void widen_x(SdkNode node, int32_t *lowest, int32_t *highest) {
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        SdkNode child = sdk_child(node, series);
        for (uint32_t index = 0; index < sdk_list_count(child, chart_series_x); index++) {
            int32_t value = chart_bounded(sdk_list_value(child, chart_series_x, index));
            *lowest = value < *lowest ? value : *lowest;
            *highest = value > *highest ? value : *highest;
        }
    }
}

static uint32_t across(const ChartPlot *plot, const ChartScale *horizontal, int32_t value) {
    uint32_t extent = plot->width * chart_quarter;
    return plot->left * chart_quarter + extent - chart_offset(horizontal, value, extent);
}

static void x_axis(const ChartPlot *plot, const ChartScale *horizontal) {
    uint32_t line = chart_caption_line();
    uint32_t ticks = chart_tick_count(horizontal, chart_ticks * chart_halves);
    for (uint32_t index = 0; index < ticks; index++) {
        int32_t value = chart_tick(horizontal, index);
        uint32_t centre = across(plot, horizontal, value) / chart_quarter;
        uint32_t half = sdk_width(sdk_value_size(value, plot->format, sdk_style_caption)) / chart_halves;
        sdk_value_draw(value, plot->format, sdk_point(centre - chart_less(half, centre), plot->top + plot->height + line / chart_halves), sdk_style_caption);
    }
}

static void points_of(SdkNode child, uint32_t order, const ChartPlot *plot, const ChartScale *horizontal) {
    uint32_t colour = chart_faded(chart_series_colour(child, order), chart_dot_alpha);
    uint32_t count = chart_less(sdk_list_count(child, chart_series_x), sdk_list_count(child, chart_series_values));
    for (uint32_t index = 0; index < count; index++) {
        uint32_t left = across(plot, horizontal, sdk_list_value(child, chart_series_x, index));
        chart_disc(left, chart_value_top(plot, sdk_list_value(child, chart_series_values, index)), chart_dot + 1, colour);
    }
}

void chart_scatter_paint(SdkNode node, SdkPoint point, SdkSize size) {
    ChartFrame frame = chart_frame_of(node, point, size);
    int32_t lowest = 0;
    int32_t highest = 0;
    widen_x(node, &lowest, &highest);
    ChartScale horizontal = chart_scale_of(lowest, highest);
    ChartPlot plot = chart_plot_of(&frame, chart_series_scale(node, false));
    uint32_t last = sdk_width(sdk_value_size(horizontal.high, plot.format, sdk_style_caption)) / chart_halves;
    plot.height -= chart_less(chart_caption_line(), plot.height);
    plot.width -= chart_less(last, plot.width);
    chart_legend(node, point, sdk_width(size));
    chart_value_axis(&plot);
    x_axis(&plot, &horizontal);
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        points_of(sdk_child(node, series), series, &plot, &horizontal);
    }
    chart_expose_series(node, chart_scatter_chart_decimals);
}
