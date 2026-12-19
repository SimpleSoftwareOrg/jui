#include "parts.h"

static const uint32_t tip_gap = 8;
static const uint32_t tip_padding = 8;
static const uint32_t tip_row_gap = 4;

uint32_t chart_selected(SdkNode node, uint32_t count) {
    uint32_t state = sdk_state(node);
    return state > 0 && state <= count ? state : 0;
}

static ChartPlot plot_now(SdkNode node) {
    ChartFrame frame = chart_frame_of(node, 0, sdk_child_size(node));
    return chart_plot_of(&frame, chart_kind_scale(node));
}

static uint32_t moved(uint32_t chosen, uint32_t key, uint32_t count) {
    if (key == sdk_key_left) {
        return chosen > 1 ? chosen - 1 : 1;
    }
    if (key == sdk_key_right) {
        return chosen < count ? chosen + 1 : count;
    }
    if (key == sdk_key_home || key == sdk_key_end) {
        return key == sdk_key_home ? 1 : count;
    }
    return 0;
}

uint32_t chart_event(SdkNode node, uint32_t kind, uint32_t argument) {
    uint32_t count = chart_categories(node);
    uint32_t chosen = chart_selected(node, count);
    if (count == 0 || (kind != sdk_event_press && kind != sdk_event_key)) {
        return 0;
    }
    if (kind == sdk_event_press) {
        ChartPlot plot = plot_now(node);
        uint32_t index = chart_less(sdk_left(argument) * count / chart_more(plot.width, 1), count - 1) + 1;
        sdk_set_state(node, index == chosen ? 0 : index);
        return 1;
    }
    sdk_set_state(node, moved(chosen, argument, count));
    return argument == sdk_key_tab || argument == sdk_key_back_tab ? 0 : 1;
}

static uint32_t row_width(SdkNode node, uint32_t index, const ChartPlot *plot) {
    uint32_t widest = 0;
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        int32_t value = sdk_list_value(sdk_child(node, series), chart_series_values, index);
        widest = chart_more(widest, sdk_width(sdk_value_size(value, plot->format, sdk_style_body)));
    }
    return widest + chart_swatch * chart_halves + tip_row_gap;
}

static void tip_rows(SdkNode node, uint32_t index, SdkPoint point, const ChartPlot *plot) {
    uint32_t line = sdk_height(sdk_value_size(0, 0, sdk_style_body));
    uint32_t top = sdk_top(point);
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        SdkNode child = sdk_child(node, series);
        uint32_t middle = (top + line / chart_halves) * chart_quarter;
        chart_disc((sdk_left(point) + chart_swatch) * chart_quarter, middle, chart_swatch, chart_series_colour(child, series));
        int32_t value = sdk_list_value(child, chart_series_values, index);
        sdk_value_draw(value, plot->format, sdk_point(sdk_left(point) + chart_swatch * chart_halves + tip_row_gap, top), sdk_style_body);
        top += line;
    }
}

static void tip_card(const ChartFrame *frame, const ChartPlot *plot, uint32_t index) {
    uint32_t item = sdk_point(frame->labels, index);
    SdkSize heading = frame->labels < sdk_slot_count ? sdk_item_size(frame->node, item, sdk_style_caption) : 0;
    uint32_t line = sdk_height(sdk_value_size(0, 0, sdk_style_body));
    uint32_t width = chart_more(sdk_width(heading), row_width(frame->node, index, plot)) + tip_padding * chart_halves;
    uint32_t height = sdk_height(heading) + line * sdk_child_count(frame->node) + tip_padding * chart_halves;
    uint32_t centre = chart_band_centre(plot, index) / chart_quarter;
    bool right = centre + tip_gap + width <= plot->left + plot->width;
    uint32_t left = right ? centre + tip_gap : centre - chart_less(tip_gap + width, centre);
    sdk_rect(sdk_point(left, plot->top), sdk_size(width, height), sdk_box_card);
    if (frame->labels < sdk_slot_count) {
        sdk_item_draw(frame->node, item, sdk_point(left + tip_padding, plot->top + tip_padding), sdk_style_caption);
    }
    tip_rows(frame->node, index, sdk_point(left + tip_padding, plot->top + tip_padding + sdk_height(heading)), plot);
}

void chart_tooltip(SdkNode node, const ChartPlot *plot) {
    sdk_focus(node, sdk_point(plot->left, plot->top), sdk_size(plot->width, plot->height));
    uint32_t chosen = chart_selected(node, plot->count);
    if (chosen == 0) {
        return;
    }
    ChartFrame frame = chart_frame_of(node, 0, 0);
    uint32_t centre = chart_band_centre(plot, chosen - 1) / chart_quarter;
    sdk_rect(sdk_point(centre, plot->top), sdk_size(1, plot->height), sdk_box_divider);
    sdk_layer(node);
    tip_card(&frame, plot, chosen - 1);
}
