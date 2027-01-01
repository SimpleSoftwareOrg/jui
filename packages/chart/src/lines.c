#include "parts.h"

typedef struct {
    uint32_t from;
    uint32_t upto;
    bool area;
} LinePart;

static uint32_t line_pen(void) {
    return chart_pen | sdk_cap_round << sdk_pen_cap_shift | sdk_join_round << sdk_pen_join_shift;
}

static int64_t baseline_value(const ChartScale *scale) {
    return scale->low > 0 ? scale->low : (scale->high < 0 ? scale->high : 0);
}

static void one_dot(SdkNode series, uint32_t order, const ChartPlot *plot, uint32_t index) {
    if (chart_has_value(series, index) && !chart_unknown(series, index)) {
        uint32_t top = chart_value_top(plot, sdk_list_wide(series, chart_series_values, index));
        chart_disc(chart_band_centre(plot, index), top, chart_dot, chart_series_colour(series, order));
    }
}

static void line_part(SdkNode series, uint32_t order, const ChartPlot *plot, LinePart part) {
    uint32_t first = sdk_path_none;
    uint32_t count = part.upto - part.from;
    for (uint32_t index = part.from; index < part.upto; index++) {
        int64_t value = sdk_list_wide(series, chart_series_values, index);
        uint32_t added = sdk_path_point(sdk_point(chart_band_centre(plot, index), chart_value_top(plot, value)));
        first = index == part.from ? added : first;
    }
    uint32_t colour = chart_series_colour(series, order);
    if (part.area && count > 1) {
        uint32_t baseline = chart_value_top(plot, baseline_value(&plot->scale));
        sdk_area(first, count, baseline | chart_area_fade << sdk_area_fade_shift, chart_faded(colour, chart_area_alpha));
    }
    sdk_stroke(first, count, colour, line_pen());
}

static uint32_t run_end(SdkNode series, uint32_t from, uint32_t count) {
    uint32_t upto = from;
    while (upto < count && !chart_unknown(series, upto)) {
        upto++;
    }
    return upto;
}

static void one_line(SdkNode series, uint32_t order, const ChartPlot *plot, bool area) {
    uint32_t count = chart_less(sdk_list_count(series, chart_series_values), plot->count);
    uint32_t from = 0;
    while (from < count) {
        uint32_t upto = run_end(series, from, count);
        if (upto == from + 1 && count > 1) {
            one_dot(series, order, plot, from);
        } else if (upto > from) {
            line_part(series, order, plot, (LinePart){from, upto, area});
        }
        from = upto + 1;
    }
}

static void guide_mark(SdkNode node, const ChartPlot *plot, uint32_t chosen) {
    if (chosen == 0) {
        return;
    }
    uint32_t left = chart_band_centre(plot, chosen - 1) / chart_quarter * chart_quarter;
    SdkPoint far = sdk_point(left + chart_quarter, (plot->top + plot->height) * chart_quarter);
    chart_block(sdk_point(left, plot->top * chart_quarter), far, chart_faded(sdk_token(sdk_token_color_text_placeholder), chart_guide_alpha));
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        one_dot(sdk_child(node, series), series, plot, chosen - 1);
    }
}

void chart_line_paint(SdkNode node, SdkPoint point, SdkSize size) {
    chart_follow(node);
    ChartFrame frame = chart_frame_of(node, point, size);
    ChartPlot plot = chart_plot_of(&frame, chart_kind_scale(node));
    (void)chart_legend(node, point, sdk_width(size));
    chart_axis_known(node, &plot);
    chart_category_axis(node, chart_line_chart_labels, &plot);
    bool area = sdk_number(node, chart_line_chart_area) != 0;
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        one_line(sdk_child(node, series), series, &plot, area);
    }
    guide_mark(node, &plot, chart_mark_aside(node, plot.count, chart_shown(node, &plot)));
    guide_mark(node, &plot, chart_shown(node, &plot));
    chart_tooltip(&frame, &plot);
    chart_expose_series(node, chart_line_chart_decimals);
}
