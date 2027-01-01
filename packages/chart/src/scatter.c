#include "parts.h"

enum {
    reach = 24 * chart_quarter,
    ring_outer = 6,
    ring_gap = 5,
    near_limit = reach * reach
};

static const uint64_t value_gap = 6;

typedef struct {
    SdkNode node;
    uint32_t count;
    ChartPlot plot;
    ChartScale horizontal;
} Cloud;

typedef struct {
    SdkNode series;
    uint32_t order;
    uint32_t index;
} Dot;

static void widen_x(SdkNode node, int64_t *lowest, int64_t *highest) {
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        SdkNode child = sdk_child(node, series);
        for (uint32_t index = 0; index < sdk_list_count(child, chart_series_x); index++) {
            int64_t value = sdk_list_wide(child, chart_series_x, index);
            *lowest = value < *lowest ? value : *lowest;
            *highest = value > *highest ? value : *highest;
        }
    }
}

static uint32_t across(const ChartPlot *plot, const ChartScale *horizontal, int64_t value) {
    uint32_t extent = plot->width * chart_quarter;
    return plot->left * chart_quarter + extent - chart_offset(horizontal, value, extent);
}

static uint32_t dots_in(SdkNode series) {
    return chart_less(sdk_list_count(series, chart_series_x), sdk_list_count(series, chart_series_values));
}

static uint32_t dot_count(SdkNode node) {
    uint32_t count = 0;
    for (uint32_t order = 0; order < sdk_child_count(node); order++) {
        count += chart_less(dots_in(sdk_child(node, order)), chart_mark_cap);
    }
    return chart_less(count, chart_mark_cap);
}

static Dot dot_of(SdkNode node, uint32_t mark) {
    uint32_t left = mark;
    for (uint32_t order = 0; order < sdk_child_count(node); order++) {
        SdkNode series = sdk_child(node, order);
        uint32_t count = chart_less(dots_in(series), chart_mark_cap);
        if (left < count) {
            return (Dot){series, order, left};
        }
        left -= count;
    }
    return (Dot){sdk_node_none, 0, 0};
}

static int64_t dot_x(const Dot *dot) {
    return sdk_list_wide(dot->series, chart_series_x, dot->index);
}

static int64_t dot_value(const Dot *dot) {
    return sdk_list_wide(dot->series, chart_series_values, dot->index);
}

static uint32_t widest_value(const ChartPlot *plot, const ChartScale *horizontal, uint32_t ticks) {
    uint32_t widest = 0;
    for (uint32_t index = 0; index < ticks; index++) {
        widest = chart_more(widest, sdk_width(sdk_value_size(chart_tick(horizontal, index), plot->format, sdk_style_caption)));
    }
    return widest;
}

static void x_axis(const ChartPlot *plot, const ChartScale *horizontal) {
    uint32_t top = plot->top + plot->height + chart_caption_line() / chart_halves;
    uint32_t ticks = chart_tick_count(horizontal, chart_ticks * chart_halves);
    uint32_t widest = widest_value(plot, horizontal, ticks);
    uint32_t overhang = widest / chart_halves - chart_less(value_gap, widest / chart_halves);
    uint32_t stride = chart_tick_stride(horizontal, plot->width, widest + value_gap + overhang);
    uint32_t first = plot->left - chart_less(value_gap, plot->left);
    for (uint32_t index = 0; index < ticks; index += stride) {
        int64_t value = chart_tick(horizontal, index);
        uint32_t centre = across(plot, horizontal, value) / chart_quarter;
        uint32_t half = sdk_width(sdk_value_size(value, plot->format, sdk_style_caption)) / chart_halves;
        sdk_value_draw(value, plot->format, sdk_point(chart_more(centre - chart_less(half, centre), first), top), sdk_style_caption);
    }
}

static SdkPoint dot_place(const Cloud *cloud, const Dot *dot) {
    return sdk_point(across(&cloud->plot, &cloud->horizontal, dot_x(dot)), chart_value_top(&cloud->plot, dot_value(dot)));
}

static Cloud cloud_of(SdkNode node, SdkPoint point, SdkSize size) {
    ChartFrame frame = chart_frame_of(node, point, size);
    int64_t lowest = 0;
    int64_t highest = 0;
    widen_x(node, &lowest, &highest);
    Cloud cloud = {node, dot_count(node), chart_plot_of(&frame, chart_series_scale(node, false)), chart_scale_of(lowest, highest)};
    uint32_t last = sdk_width(sdk_value_size(cloud.horizontal.high, cloud.plot.format, sdk_style_caption)) / chart_halves;
    cloud.plot.height -= chart_less(chart_caption_line(), cloud.plot.height);
    cloud.plot.width -= chart_less(last, cloud.plot.width);
    return cloud;
}

static uint32_t apart(uint32_t first, uint32_t second) {
    return chart_less(first > second ? first - second : second - first, reach + 1);
}

static uint32_t dot_at(const Cloud *cloud, SdkPoint point) {
    uint32_t left = (cloud->plot.left + sdk_left(point)) * chart_quarter + chart_halves;
    uint32_t top = (cloud->plot.top + sdk_top(point)) * chart_quarter + chart_halves;
    uint32_t nearest = near_limit;
    uint32_t mark = 0;
    for (uint32_t index = 0; index < cloud->count; index++) {
        Dot dot = dot_of(cloud->node, index);
        SdkPoint place = dot_place(cloud, &dot);
        uint32_t wide = apart(sdk_left(place), left);
        uint32_t tall = apart(sdk_top(place), top);
        if (wide * wide + tall * tall <= nearest) {
            nearest = wide * wide + tall * tall;
            mark = index + 1;
        }
    }
    return mark;
}

static void dots(const Cloud *cloud) {
    for (uint32_t order = 0; order < sdk_child_count(cloud->node); order++) {
        Dot dot = {sdk_child(cloud->node, order), order, 0};
        uint32_t colour = chart_faded(chart_series_colour(dot.series, order), chart_dot_alpha);
        for (uint32_t count = dots_in(dot.series); dot.index < count; dot.index++) {
            SdkPoint place = dot_place(cloud, &dot);
            chart_disc(sdk_left(place), sdk_top(place), chart_dot + 1, colour);
        }
    }
}

static void ring(const Cloud *cloud, uint32_t mark) {
    if (mark > 0) {
        Dot dot = dot_of(cloud->node, mark - 1);
        SdkPoint place = dot_place(cloud, &dot);
        uint32_t colour = chart_series_colour(dot.series, dot.order);
        chart_disc(sdk_left(place), sdk_top(place), ring_outer + chart_halves, colour);
        chart_disc(sdk_left(place), sdk_top(place), ring_outer, sdk_token(sdk_token_color_background));
        chart_disc(sdk_left(place), sdk_top(place), ring_gap, colour);
    }
}

static void scatter_tip(const Cloud *cloud, uint32_t mark, SdkPoint point, SdkSize size) {
    Dot dot = dot_of(cloud->node, mark);
    SdkPoint place = dot_place(cloud, &dot);
    uint32_t left = sdk_left(place) / chart_quarter;
    uint32_t top = sdk_top(place) / chart_quarter;
    ChartTipPlace tip = {sdk_left(point), sdk_top(point), sdk_width(size), sdk_height(size), left, ring_outer, top};
    chart_tip(cloud->node, mark, &tip);
}

void chart_scatter_paint(SdkNode node, SdkPoint point, SdkSize size) {
    Cloud cloud = cloud_of(node, point, size);
    const ChartPlot *plot = &cloud.plot;
    (void)chart_legend(node, point, sdk_width(size));
    chart_value_axis(plot);
    x_axis(plot, &cloud.horizontal);
    dots(&cloud);
    SdkPoint hover = sdk_hover_point(node);
    uint32_t shown = chart_mark_shown(node, cloud.count, hover == sdk_hover_none ? 0 : dot_at(&cloud, hover));
    ring(&cloud, chart_mark_aside(node, cloud.count, shown));
    ring(&cloud, shown);
    ChartFrame frame = chart_frame_of(node, point, size);
    chart_plot_target(&frame, plot);
    if (shown > 0) {
        scatter_tip(&cloud, shown - 1, point, size);
    }
    chart_expose_scatter(node, chart_selected(node, cloud.count));
}

ChartTipRow chart_scatter_row(SdkNode node, uint32_t mark, uint32_t order) {
    Dot dot = dot_of(node, mark);
    bool named = sdk_text_length(dot.series, chart_series_label) > 0;
    ChartTipRow row = {.node = dot.series, .name = chart_series_label, .present = order > 0 || named};
    row.colour = order == (named ? 0 : 1) ? chart_series_colour(dot.series, dot.order) : 0;
    if (order == 0) {
        return row;
    }
    row.letter = order == 1 ? 'x' : 'y';
    row.slot = order == 1 ? chart_series_x : chart_series_values;
    row.item = dot.index + 1;
    row.format = chart_format(node, chart_scatter_chart_decimals);
    return row;
}

static bool after(const Dot *first, const Dot *second) {
    int64_t left = dot_x(first);
    int64_t other_left = dot_x(second);
    int64_t top = dot_value(first);
    int64_t other_top = dot_value(second);
    if (left != other_left || top != other_top) {
        return left != other_left ? left > other_left : top > other_top;
    }
    return first->order != second->order ? first->order > second->order : first->index > second->index;
}

static uint32_t extreme(SdkNode node, uint32_t count, uint32_t beyond, bool lowest) {
    uint32_t found = 0;
    for (uint32_t mark = 1; mark <= count; mark++) {
        Dot dot = dot_of(node, mark - 1);
        Dot from = dot_of(node, beyond > 0 ? beyond - 1 : 0);
        Dot best = dot_of(node, found > 0 ? found - 1 : 0);
        bool allowed = beyond == 0 || (lowest ? after(&dot, &from) : after(&from, &dot));
        bool better = found == 0 || (lowest ? after(&best, &dot) : after(&dot, &best));
        found = allowed && better ? mark : found;
    }
    return found;
}

static uint32_t moved_dot(SdkNode node, uint32_t count, uint32_t chosen, uint32_t key) {
    if (key == sdk_key_home || key == sdk_key_end) {
        return extreme(node, count, 0, key == sdk_key_home);
    }
    if (key != sdk_key_left && key != sdk_key_right) {
        return 0;
    }
    uint32_t found = extreme(node, count, chosen, chosen == 0 || key == sdk_key_right);
    return found == 0 ? chosen : found;
}

uint32_t chart_scatter_event(SdkNode node, uint32_t kind, uint32_t argument) {
    Cloud cloud = cloud_of(node, 0, sdk_child_size(node));
    if (cloud.count == 0 || !chart_takes(kind)) {
        return 0;
    }
    if (kind == sdk_event_part) {
        return dot_at(&cloud, argument);
    }
    uint32_t chosen = chart_selected(node, cloud.count);
    SdkPoint point = chart_event_point(&cloud.plot, kind, argument);
    uint32_t wanted = kind != sdk_event_key ? dot_at(&cloud, point) : moved_dot(node, cloud.count, chosen, argument);
    return chart_mark_event(node, kind, argument, (ChartPick){chosen, wanted});
}
