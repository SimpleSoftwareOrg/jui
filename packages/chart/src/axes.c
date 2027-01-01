#include "parts.h"
#include "rt/conv.h"

static const uint32_t axis_gap = 6;
static const uint32_t legend_gap = 12;
static const uint32_t category_limit = 4096;
static const int32_t compact_from = 10000;
static const uint32_t tick_limit = 32;
static const uint32_t readable_share = 4;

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
    sdk_text_draw_width(series, chart_series_label, sdk_point(text_left, sdk_top(point)), sdk_style_caption | sdk_text_one_line | sdk_text_uncut);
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
    int64_t unit = 1;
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

static uint32_t stride_through(uint32_t spaces, uint32_t zero, uint32_t extent, uint32_t needed) {
    for (uint32_t stride = 1; stride <= spaces; stride++) {
        if (spaces % stride == 0 && zero % stride == 0 && extent * stride >= needed * spaces) {
            return stride;
        }
    }
    return 0;
}

uint32_t chart_tick_stride(const ChartScale *scale, uint32_t extent, uint32_t needed) {
    uint32_t spaces = chart_tick_count(scale, tick_limit) - 1;
    bool crosses = scale->low < 0 && scale->high > 0;
    uint32_t zero = crosses ? conv_low_u32((uint64_t)(-scale->low / scale->step)) : 0;
    uint32_t stride = stride_through(spaces, zero, extent, needed);
    stride = stride > 0 ? stride : stride_through(spaces, 0, extent, needed);
    return stride > 0 ? stride : spaces + 1;
}

static uint32_t readable_line(void) {
    uint32_t font = sdk_token(sdk_token_font_size_caption);
    return font + font / readable_share;
}

static void value_label(const ChartPlot *plot, int64_t value, uint32_t top) {
    SdkSize text = sdk_value_size(value, plot->format, sdk_style_caption);
    uint32_t left = plot->left - chart_less(axis_gap + sdk_width(text), plot->left);
    sdk_value_draw(value, plot->format, sdk_point(left, top - chart_less(chart_caption_line() / chart_halves, top)), sdk_style_caption);
}

void chart_value_axis(const ChartPlot *plot) {
    uint32_t stride = chart_tick_stride(&plot->scale, plot->height, readable_line());
    for (uint32_t index = 0; index < chart_tick_count(&plot->scale, tick_limit); index++) {
        int64_t value = chart_tick(&plot->scale, index);
        uint32_t top = chart_value_top(plot, value) / chart_quarter;
        sdk_rect(sdk_point(plot->left, top), sdk_size(plot->width, 1), sdk_box_divider);
        if (index % stride == 0) {
            value_label(plot, value, top);
        }
    }
}

static uint32_t past_plot(const ChartPlot *plot, uint32_t index, uint32_t width) {
    uint32_t centre = chart_band_centre(plot, index) / chart_quarter - plot->left;
    uint32_t nearest = chart_less(centre, plot->width - chart_less(centre, plot->width));
    return width / chart_halves - chart_less(nearest, width / chart_halves);
}

static uint32_t label_stride(SdkNode node, uint32_t slot, const ChartPlot *plot, uint32_t count) {
    uint32_t widest = 0;
    for (uint32_t index = 0; index < count; index++) {
        widest = chart_more(widest, sdk_width(sdk_item_size(node, sdk_point(slot, index), sdk_style_caption)));
    }
    uint32_t width = chart_more(plot->width, 1);
    uint32_t stride = chart_more(((widest + axis_gap) * count + width - 1) / width, 1);
    for (; stride < count; stride++) {
        uint32_t moved = past_plot(plot, 0, widest) + past_plot(plot, (count - 1) / stride * stride, widest);
        if (plot->width * stride >= (widest + axis_gap + moved) * plot->count) {
            return stride;
        }
    }
    return stride;
}

static SdkSize label_span(SdkNode node, uint32_t item, const ChartPlot *plot, uint32_t index) {
    uint32_t width = sdk_width(sdk_item_size(node, item, sdk_style_caption));
    uint32_t centre = chart_band_centre(plot, index) / chart_quarter;
    uint32_t left = chart_more(centre - chart_less(width / chart_halves, centre), plot->left);
    uint32_t last = plot->left + plot->width - chart_less(width, plot->width);
    return sdk_size(chart_less(left, last), width);
}

static uint32_t labelled(SdkNode node, uint32_t slot, const ChartPlot *plot) {
    return chart_less(chart_less(sdk_list_count(node, slot), category_limit), plot->count);
}

void chart_category_axis(SdkNode node, uint32_t slot, const ChartPlot *plot) {
    uint32_t count = labelled(node, slot, plot);
    uint32_t stride = count > 0 ? label_stride(node, slot, plot, count) : 1;
    for (uint32_t index = 0; index < count; index += stride) {
        uint32_t item = sdk_point(slot, index);
        uint32_t left = sdk_width(label_span(node, item, plot, index));
        sdk_item_draw(node, item, sdk_point(left, plot->top + plot->height + axis_gap / chart_halves), sdk_style_caption);
    }
}

static uint32_t label_at(SdkNode node, uint32_t slot, const ChartPlot *plot, uint32_t across) {
    uint32_t count = labelled(node, slot, plot);
    uint32_t stride = count > 0 ? label_stride(node, slot, plot, count) : 1;
    for (uint32_t index = 0; index < count; index += stride) {
        SdkSize span = label_span(node, sdk_point(slot, index), plot, index);
        if (across >= sdk_width(span) && across < sdk_width(span) + sdk_height(span)) {
            return index + 1;
        }
    }
    return 0;
}

uint32_t chart_category_at(const ChartFrame *frame, const ChartPlot *plot, SdkPoint point) {
    uint32_t label = sdk_top(point) >= plot->height ? label_at(frame->node, frame->labels, plot, plot->left + sdk_left(point)) : 0;
    uint32_t band = chart_less(sdk_left(point) * plot->count / chart_more(plot->width, 1), plot->count - 1);
    return label > 0 ? label : band + 1;
}

uint32_t chart_band_centre(const ChartPlot *plot, uint32_t index) {
    uint32_t count = chart_more(plot->count, 1);
    return plot->left * chart_quarter + plot->width * chart_quarter * (index * chart_halves + 1) / (count * chart_halves);
}

uint32_t chart_value_top(const ChartPlot *plot, int64_t value) {
    return plot->top * chart_quarter + chart_offset(&plot->scale, value, plot->height * chart_quarter);
}
