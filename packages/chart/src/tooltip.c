#include "parts.h"

enum {
    pending_shift = 16,
    pinned_mask = 65535,
    digit_base = 10
};

static const uint32_t tip_gap = 8;
static const uint32_t tip_padding = 8;
static const uint32_t swatch_gap = 6;
static const uint32_t value_gap = 16;

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t line;
    uint32_t index;
    uint32_t format;
    uint32_t rows;
    uint32_t more;
} TipCard;

uint32_t chart_selected(SdkNode node, uint32_t count) {
    uint32_t pinned = sdk_state(node) & pinned_mask;
    return pinned <= count ? pinned : 0;
}

bool chart_has_value(SdkNode series, uint32_t index) {
    return index < sdk_list_count(series, chart_series_values);
}

static uint32_t category_at(SdkPoint point, const ChartPlot *plot) {
    return chart_less(sdk_left(point) * plot->count / chart_more(plot->width, 1), plot->count - 1) + 1;
}

uint32_t chart_shown(SdkNode node, const ChartPlot *plot) {
    SdkPoint point = sdk_hover_point(node);
    return point == sdk_hover_none || plot->count == 0 ? chart_selected(node, plot->count) : category_at(point, plot);
}

uint32_t chart_set_aside(SdkNode node, const ChartPlot *plot) {
    uint32_t pinned = chart_selected(node, plot->count);
    return pinned == chart_shown(node, plot) ? 0 : pinned;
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

static uint32_t released(uint32_t chosen, uint32_t pending, bool inside) {
    if (!inside || pending == 0) {
        return chosen;
    }
    return pending == chosen ? 0 : pending;
}

uint32_t chart_event(SdkNode node, uint32_t kind, uint32_t argument) {
    ChartFrame frame = chart_frame_of(node, 0, sdk_child_size(node));
    ChartPlot plot = chart_plot_of(&frame, chart_kind_scale(node));
    uint32_t chosen = chart_selected(node, plot.count);
    if (plot.count == 0 || kind > sdk_event_key) {
        return 0;
    }
    if (kind == sdk_event_press) {
        sdk_set_state(node, chosen | category_at(argument, &plot) << pending_shift);
        return 1;
    }
    if (kind == sdk_event_release) {
        sdk_set_state(node, released(chosen, sdk_state(node) >> pending_shift, argument != 0));
        return 1;
    }
    sdk_set_state(node, moved(chosen, argument, plot.count));
    return argument == sdk_key_tab || argument == sdk_key_back_tab ? 0 : 1;
}

static void put_more(uint32_t more) {
    uint32_t unit = 1;
    while (more / unit >= digit_base) {
        unit *= digit_base;
    }
    sdk_scratch_clear();
    (void)sdk_scratch_put('+');
    for (; unit > 0; unit /= digit_base) {
        (void)sdk_scratch_put('0' + more / unit % digit_base);
    }
}

static uint32_t heading_slot(const ChartFrame *frame, uint32_t index) {
    return sdk_option(frame->labels, index, sdk_option_label);
}

static SdkSize heading_size(const ChartFrame *frame, uint32_t index) {
    bool named = index < sdk_list_count(frame->node, frame->labels);
    return named ? sdk_text_size(frame->node, heading_slot(frame, index), sdk_style_caption, sdk_pack_mask) : 0;
}

static uint32_t rows_width(SdkNode node, uint32_t index, uint32_t format) {
    uint32_t names = 0;
    uint32_t values = 0;
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        SdkNode child = sdk_child(node, series);
        if (chart_has_value(child, index)) {
            names = chart_more(names, sdk_width(sdk_text_size(child, chart_series_label, sdk_style_body, sdk_pack_mask)));
            values = chart_more(values, sdk_width(sdk_value_size(sdk_list_value(child, chart_series_values, index), format, sdk_style_body)));
        }
    }
    return chart_swatch * chart_halves + swatch_gap + names + (names > 0 ? value_gap : 0) + values;
}

static uint32_t rows_at(SdkNode node, uint32_t index) {
    uint32_t rows = 0;
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        rows += chart_has_value(sdk_child(node, series), index) ? 1 : 0;
    }
    return rows;
}

static void tip_row(SdkNode series, uint32_t order, const TipCard *card, uint32_t top) {
    int32_t value = sdk_list_value(series, chart_series_values, card->index);
    uint32_t value_width = sdk_width(sdk_value_size(value, card->format, sdk_style_body));
    uint32_t value_left = card->left + card->width - chart_less(value_width, card->width);
    uint32_t name_left = card->left + chart_swatch * chart_halves + swatch_gap;
    uint32_t middle = (top + card->line / chart_halves) * chart_quarter;
    chart_disc((card->left + chart_swatch) * chart_quarter, middle, chart_swatch, chart_series_colour(series, order));
    if (value_left > name_left + value_gap) {
        uint32_t room = value_left - name_left - value_gap;
        sdk_text_draw_width(series, chart_series_label, sdk_point(name_left, top), sdk_style_body | sdk_text_one_line | room << sdk_text_width_shift);
    }
    sdk_value_draw(value, card->format, sdk_point(value_left, top), sdk_style_body);
}

static void tip_rows(SdkNode node, const TipCard *card, uint32_t top) {
    uint32_t drawn = 0;
    for (uint32_t series = 0; series < sdk_child_count(node) && drawn < card->rows; series++) {
        SdkNode child = sdk_child(node, series);
        if (chart_has_value(child, card->index)) {
            tip_row(child, series, card, top + card->line * drawn);
            drawn++;
        }
    }
    if (card->more > 0) {
        put_more(card->more);
        uint32_t style = sdk_style_body | sdk_text_one_line | card->width << sdk_text_width_shift;
        sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(card->left + chart_swatch * chart_halves + swatch_gap, top + card->line * drawn), style);
    }
}

static uint32_t tip_left(const ChartPlot *plot, uint32_t index, uint32_t half, uint32_t width) {
    uint32_t centre = chart_band_centre(plot, index) / chart_quarter;
    uint32_t reach = half + tip_gap;
    if (centre + reach + width <= plot->left + plot->width) {
        return centre + reach;
    }
    return centre >= plot->left + reach + width ? centre - reach - width : plot->left;
}

static void tip_heading(const ChartFrame *frame, const TipCard *card) {
    uint32_t style = sdk_style_caption | sdk_text_one_line | card->width << sdk_text_width_shift;
    if (heading_size(frame, card->index) > 0) {
        sdk_text_draw_width(frame->node, heading_slot(frame, card->index), sdk_point(card->left, card->top), style);
    }
}

static void tip_card(const ChartFrame *frame, const ChartPlot *plot, uint32_t index) {
    SdkSize heading = heading_size(frame, index);
    uint32_t line = sdk_height(sdk_value_size(0, 0, sdk_style_body));
    uint32_t format = plot->format & sdk_format_decimals_mask;
    uint32_t spare = plot->height - chart_less(sdk_height(heading) + tip_padding * chart_halves, plot->height);
    uint32_t room = chart_more(spare / chart_more(line, 1), 1);
    uint32_t total = rows_at(frame->node, index);
    uint32_t rows = total > room ? room - 1 : total;
    uint32_t inner = chart_more(sdk_width(heading), rows_width(frame->node, index, format));
    inner = chart_less(inner, plot->width - chart_less(tip_padding * chart_halves, plot->width));
    uint32_t half = sdk_kind(frame->node) == chart_bar_chart ? plot->width / (plot->count * chart_halves) : 0;
    uint32_t left = tip_left(plot, index, half, inner + tip_padding * chart_halves);
    TipCard card = {left + tip_padding, plot->top + tip_padding, inner, line, index, format, rows, total - rows};
    uint32_t height = sdk_height(heading) + line * chart_less(total, room) + tip_padding * chart_halves;
    sdk_rect(sdk_point(left, plot->top), sdk_size(inner + tip_padding * chart_halves, height), sdk_box_card);
    tip_heading(frame, &card);
    tip_rows(frame->node, &card, card.top + sdk_height(heading));
}

void chart_tooltip(SdkNode node, const ChartPlot *plot) {
    sdk_focus(node, sdk_point(plot->left, plot->top), sdk_size(plot->width, plot->height));
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(sdk_point(plot->left, plot->top), sdk_size(plot->width, plot->height), sdk_box_focus_ring);
    }
    uint32_t shown = chart_shown(node, plot);
    if (shown > 0) {
        ChartFrame frame = chart_frame_of(node, 0, 0);
        tip_card(&frame, plot, shown - 1);
    }
}
