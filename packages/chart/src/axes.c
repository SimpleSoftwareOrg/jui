#include "parts.h"

static const uint32_t axis_gap = 6;
static const uint32_t legend_gap = 12;
static const uint32_t category_limit = 4096;
static const int32_t compact_from = 10000;
static const uint32_t tick_limit = 32;

uint32_t chart_caption_line(void) {
    return sdk_height(sdk_value_size(0, 0, sdk_style_caption));
}

static uint32_t legend_height(SdkNode node) {
    for (uint32_t index = 0; index < sdk_child_count(node); index++) {
        if (sdk_text_length(sdk_child(node, index), chart_series_label) > 0) {
            return chart_caption_line() + axis_gap;
        }
    }
    return 0;
}

static uint32_t legend_entry(SdkNode series, uint32_t order, SdkPoint point) {
    SdkSize text = sdk_text_size(series, chart_series_label, sdk_style_caption, sdk_pack_mask);
    if (sdk_width(text) == 0) {
        return 0;
    }
    uint32_t middle = sdk_top(point) + sdk_height(text) / chart_halves;
    chart_disc((sdk_left(point) + chart_swatch) * chart_quarter, middle * chart_quarter, chart_swatch, chart_series_colour(series, order));
    uint32_t text_left = sdk_left(point) + chart_swatch * chart_halves + axis_gap;
    sdk_text_draw(series, chart_series_label, sdk_point(text_left, sdk_top(point)), sdk_style_caption);
    return text_left - sdk_left(point) + sdk_width(text) + legend_gap;
}

uint32_t chart_legend(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t left = sdk_left(point);
    for (uint32_t index = 0; index < sdk_child_count(node) && left < sdk_left(point) + width; index++) {
        left += legend_entry(sdk_child(node, index), index, sdk_point(left, sdk_top(point)));
    }
    return legend_height(node);
}

static uint32_t value_format(uint32_t decimals, const ChartScale *scale) {
    int32_t unit = 1;
    for (uint32_t index = 0; index < decimals; index++) {
        unit *= chart_base;
    }
    bool large = scale->high / unit >= compact_from || scale->low / unit <= -compact_from;
    return large ? decimals | sdk_format_compact : decimals;
}

static uint32_t widest_tick(const ChartScale *scale, uint32_t format) {
    uint32_t widest = 0;
    for (uint32_t index = 0; index < chart_tick_count(scale, tick_limit); index++) {
        widest = chart_more(widest, sdk_width(sdk_value_size(chart_tick(scale, index), format, sdk_style_caption)));
    }
    return widest;
}

ChartPlot chart_plot_of(const ChartFrame *frame, ChartScale scale) {
    uint32_t line = chart_caption_line();
    uint32_t format = value_format(frame->decimals, &scale);
    uint32_t axis = widest_tick(&scale, format) + axis_gap;
    uint32_t legend = legend_height(frame->node);
    uint32_t below = sdk_list_count(frame->node, frame->labels) > 0 ? line + axis_gap : line / chart_halves;
    uint32_t above = legend + line / chart_halves;
    uint32_t height = sdk_height(frame->size);
    ChartPlot plot = {sdk_left(frame->point) + axis, sdk_top(frame->point) + above, sdk_width(frame->size) - chart_less(axis, sdk_width(frame->size)),
                      height - chart_less(above + below, height), chart_less(chart_categories(frame->node), category_limit), format, scale};
    return plot;
}

void chart_value_axis(const ChartPlot *plot) {
    uint32_t line = chart_caption_line();
    for (uint32_t index = 0; index < chart_tick_count(&plot->scale, tick_limit); index++) {
        int32_t value = chart_tick(&plot->scale, index);
        uint32_t top = chart_value_top(plot, value) / chart_quarter;
        SdkSize text = sdk_value_size(value, plot->format, sdk_style_caption);
        sdk_rect(sdk_point(plot->left, top), sdk_size(plot->width, 1), sdk_box_divider);
        uint32_t left = plot->left - chart_less(axis_gap + sdk_width(text), plot->left);
        sdk_value_draw(value, plot->format, sdk_point(left, top - chart_less(line / chart_halves, top)), sdk_style_caption);
    }
}

static uint32_t label_stride(SdkNode node, uint32_t slot, const ChartPlot *plot, uint32_t count) {
    uint32_t widest = 0;
    for (uint32_t index = 0; index < count; index++) {
        widest = chart_more(widest, sdk_width(sdk_item_size(node, sdk_point(slot, index), sdk_style_caption)));
    }
    uint32_t needed = (widest + axis_gap) * count;
    return chart_more((needed + plot->width - 1) / chart_more(plot->width, 1), 1);
}

void chart_category_axis(SdkNode node, uint32_t slot, const ChartPlot *plot) {
    uint32_t count = chart_less(sdk_list_count(node, slot), category_limit);
    uint32_t stride = count > 0 ? label_stride(node, slot, plot, count) : 1;
    for (uint32_t index = 0; index < count && index < plot->count; index += stride) {
        uint32_t item = sdk_point(slot, index);
        uint32_t centre = chart_band_centre(plot, index) / chart_quarter;
        uint32_t half = sdk_width(sdk_item_size(node, item, sdk_style_caption)) / chart_halves;
        sdk_item_draw(node, item, sdk_point(centre - chart_less(half, centre), plot->top + plot->height + axis_gap / chart_halves), sdk_style_caption);
    }
}

uint32_t chart_band_centre(const ChartPlot *plot, uint32_t index) {
    uint32_t count = chart_more(plot->count, 1);
    return plot->left * chart_quarter + plot->width * chart_quarter * (index * chart_halves + 1) / (count * chart_halves);
}

uint32_t chart_value_top(const ChartPlot *plot, int32_t value) {
    return plot->top * chart_quarter + chart_offset(&plot->scale, value, plot->height * chart_quarter);
}
