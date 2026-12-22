#include "parts.h"

static const uint32_t pie_gap = 12;
static const uint32_t legend_gap = 6;
static const uint32_t donut_share = 60;
static const uint32_t turn_bits = 12;
static const uint32_t total_limit = 524287;
static const uint32_t start_turn = 3072;

static int32_t pie_total(SdkNode node, uint32_t count) {
    int32_t total = 0;
    for (uint32_t index = 0; index < count; index++) {
        int32_t value = chart_bounded(sdk_list_value(node, chart_pie_chart_values, index));
        total = chart_bounded(total + (value > 0 ? value : 0));
    }
    return total;
}

static uint32_t legend_width(SdkNode node, uint32_t count) {
    uint32_t widest = 0;
    for (uint32_t index = 0; index < count; index++) {
        widest = chart_more(widest, sdk_width(sdk_item_size(node, sdk_point(chart_pie_chart_labels, index), sdk_style_caption)));
    }
    return widest > 0 ? widest + chart_swatch * chart_halves + legend_gap + pie_gap : 0;
}

static void pie_legend(SdkNode node, uint32_t count, SdkPoint point) {
    uint32_t line = chart_caption_line();
    for (uint32_t index = 0; index < count; index++) {
        uint32_t top = sdk_top(point) + line * index;
        uint32_t middle = (top + line / chart_halves) * chart_quarter;
        chart_disc((sdk_left(point) + chart_swatch) * chart_quarter, middle, chart_swatch, chart_colour(index));
        SdkPoint text = sdk_point(sdk_left(point) + chart_swatch * chart_halves + legend_gap, top);
        sdk_item_draw(node, sdk_point(chart_pie_chart_labels, index), text, sdk_style_caption);
    }
}

static uint32_t turn_of(uint32_t part, uint32_t whole) {
    uint32_t shift = 0;
    while ((whole >> shift) > total_limit) {
        shift++;
    }
    return (part >> shift << turn_bits) / chart_more(whole >> shift, 1);
}

static void slices(SdkNode node, uint32_t count, SdkPoint centre, uint32_t radii) {
    uint32_t total = (uint32_t)pie_total(node, count);
    uint32_t done = 0;
    for (uint32_t index = 0; index < count && total > 0; index++) {
        int32_t value = chart_bounded(sdk_list_value(node, chart_pie_chart_values, index));
        uint32_t part = value > 0 ? (uint32_t)value : 0;
        uint32_t start = turn_of(done, total);
        uint32_t sweep = turn_of(done + part, total) - start;
        done += part;
        if (sweep > 0) {
            sdk_arc(centre, radii, sdk_point((start + start_turn) % sdk_turn_whole, sweep), chart_colour(index));
        }
    }
}

static void centre_total(SdkNode node, uint32_t count, SdkPoint middle) {
    uint32_t format = chart_format(node, chart_pie_chart_decimals);
    int32_t total = pie_total(node, count);
    SdkSize text = sdk_value_size(total, format, sdk_style_strong);
    uint32_t left = sdk_left(middle) - chart_less(sdk_width(text) / chart_halves, sdk_left(middle));
    sdk_value_draw(total, format, sdk_point(left, sdk_top(middle) - chart_less(sdk_height(text) / chart_halves, sdk_top(middle))), sdk_style_strong);
}

void chart_pie_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t count = sdk_list_count(node, chart_pie_chart_values);
    uint32_t legend = legend_width(node, count);
    uint32_t room = sdk_width(size) - chart_less(legend, sdk_width(size));
    uint32_t diameter = chart_less(room, sdk_height(size));
    uint32_t radius = diameter / chart_halves;
    SdkPoint middle = sdk_point(sdk_left(point) + radius, sdk_top(point) + sdk_height(size) / chart_halves);
    uint32_t outer = radius * chart_quarter;
    bool donut = sdk_number(node, chart_pie_chart_donut) != 0;
    uint32_t inner = donut ? outer * donut_share / chart_percent : 0;
    slices(node, count, sdk_point(sdk_left(middle) * chart_quarter, sdk_top(middle) * chart_quarter), sdk_point(outer, inner));
    if (donut) {
        centre_total(node, count, middle);
    }
    chart_expose_pie(node, count, pie_total(node, count));
    uint32_t listed = chart_caption_line() * count;
    pie_legend(node, count, sdk_point(sdk_left(point) + diameter + pie_gap, sdk_top(middle) - chart_less(listed / chart_halves, sdk_top(middle))));
}
