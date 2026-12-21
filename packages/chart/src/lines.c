#include "parts.h"

static uint32_t line_pen(void) {
    return chart_pen | sdk_cap_round << sdk_pen_cap_shift | sdk_join_round << sdk_pen_join_shift;
}

static int32_t baseline_value(const ChartScale *scale) {
    return scale->low > 0 ? scale->low : (scale->high < 0 ? scale->high : 0);
}

static void one_line(SdkNode series, uint32_t order, const ChartPlot *plot, bool area) {
    uint32_t count = chart_less(sdk_list_count(series, chart_series_values), plot->count);
    uint32_t first = sdk_path_none;
    for (uint32_t index = 0; index < count; index++) {
        int32_t value = sdk_list_value(series, chart_series_values, index);
        uint32_t added = sdk_path_point(sdk_point(chart_band_centre(plot, index), chart_value_top(plot, value)));
        first = index == 0 ? added : first;
    }
    uint32_t colour = chart_series_colour(series, order);
    if (area && count > 1) {
        uint32_t baseline = chart_value_top(plot, baseline_value(&plot->scale));
        sdk_area(first, count, baseline | chart_area_fade << sdk_area_fade_shift, chart_faded(colour, chart_area_alpha));
    }
    sdk_stroke(first, count, colour, line_pen());
}

static void selected_dots(SdkNode node, const ChartPlot *plot) {
    uint32_t chosen = chart_selected(node, plot->count);
    for (uint32_t series = 0; series < sdk_child_count(node) && chosen > 0; series++) {
        SdkNode child = sdk_child(node, series);
        uint32_t top = chart_value_top(plot, sdk_list_value(child, chart_series_values, chosen - 1));
        chart_disc(chart_band_centre(plot, chosen - 1), top, chart_dot, chart_series_colour(child, series));
    }
}

void chart_line_paint(SdkNode node, SdkPoint point, SdkSize size) {
    ChartFrame frame = chart_frame_of(node, point, size);
    ChartPlot plot = chart_plot_of(&frame, chart_kind_scale(node));
    chart_legend(node, point, sdk_width(size));
    chart_value_axis(&plot);
    chart_category_axis(node, chart_line_chart_labels, &plot);
    bool area = sdk_number(node, chart_line_chart_area) != 0;
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        one_line(sdk_child(node, series), series, &plot, area);
    }
    selected_dots(node, &plot);
    chart_tooltip(node, &plot);
    chart_expose_series(node, chart_line_chart_decimals);
}
