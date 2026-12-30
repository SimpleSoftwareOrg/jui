#include "parts.h"

enum {
    digit_base = 10,
    share_format = sdk_format_percent | 1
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
    uint32_t mark;
    uint32_t rows;
    uint32_t more;
} TipCard;

typedef struct {
    uint32_t names;
    uint32_t values;
    uint32_t count;
} TipExtent;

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

static uint32_t name_of(const ChartTipRow *row) {
    if (row->letter == 0) {
        return row->name;
    }
    sdk_scratch_clear();
    (void)sdk_scratch_put(row->letter);
    return sdk_ref_scratch;
}

static uint32_t name_width(const ChartTipRow *row) {
    uint32_t name = name_of(row);
    return name == sdk_slot_count ? 0 : sdk_width(sdk_text_size(row->node, name, sdk_style_body, sdk_pack_mask));
}

uint32_t chart_row_figure(const ChartTipRow *row) {
    return chart_unknown(row->node, row->item - 1) ? chart_unknown_words(row->node) : sdk_figure(row->node, row->slot, row->item, row->format);
}

static bool shared(const ChartTipRow *row) {
    return row->item == 0 && row->name == sdk_slot_count;
}

static uint32_t value_width(const ChartTipRow *row) {
    if (row->item != 0) {
        return sdk_width(sdk_text_size(row->node, chart_row_figure(row), sdk_style_body, sdk_pack_mask));
    }
    return shared(row) ? sdk_width(sdk_value_size(row->share, share_format, sdk_style_body)) : 0;
}

static TipExtent extent_of(SdkNode node, uint32_t mark) {
    TipExtent extent = {0, 0, 0};
    for (uint32_t order = 0; order < chart_tip_rows(node); order++) {
        ChartTipRow row = chart_tip_row(node, mark, order);
        if (row.present) {
            extent.names = chart_more(extent.names, name_width(&row));
            extent.values = chart_more(extent.values, value_width(&row));
            extent.count++;
        }
    }
    return extent;
}

static uint32_t rows_width(const TipExtent *extent) {
    uint32_t gap = extent->names > 0 ? value_gap : 0;
    return chart_swatch * chart_halves + swatch_gap + extent->names + gap + extent->values;
}

static void draw_name(const ChartTipRow *row, SdkPoint point, uint32_t end) {
    uint32_t name = name_of(row);
    if (name != sdk_slot_count && end > sdk_left(point)) {
        uint32_t room = end - sdk_left(point);
        sdk_text_draw_width(row->node, name, point, sdk_style_body | sdk_text_one_line | room << sdk_text_width_shift);
    }
}

static void draw_row(const ChartTipRow *row, const TipCard *card, uint32_t top) {
    uint32_t right = card->left + card->width;
    uint32_t value_left = right - chart_less(value_width(row), card->width);
    uint32_t name_left = card->left + chart_swatch * chart_halves + swatch_gap;
    if (row->colour != 0) {
        uint32_t middle = (top + card->line / chart_halves) * chart_quarter;
        chart_disc((card->left + chart_swatch) * chart_quarter, middle, chart_swatch, row->colour);
    }
    draw_name(row, sdk_point(name_left, top), value_left < right ? value_left - chart_less(value_gap, value_left) : right);
    if (row->item != 0) {
        sdk_text_draw_width(row->node, chart_row_figure(row), sdk_point(value_left, top), sdk_style_body | sdk_text_one_line | sdk_text_uncut);
    } else if (shared(row)) {
        sdk_value_draw(row->share, share_format, sdk_point(value_left, top), sdk_style_body);
    }
}

static void tip_rows(SdkNode node, const TipCard *card, uint32_t top) {
    uint32_t drawn = 0;
    for (uint32_t order = 0; order < chart_tip_rows(node) && drawn < card->rows; order++) {
        ChartTipRow row = chart_tip_row(node, card->mark, order);
        if (row.present) {
            draw_row(&row, card, top + card->line * drawn);
            drawn++;
        }
    }
    if (card->more > 0) {
        put_more(card->more);
        uint32_t style = sdk_style_body | sdk_text_one_line | card->width << sdk_text_width_shift;
        sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(card->left + chart_swatch * chart_halves + swatch_gap, top + card->line * drawn), style);
    }
}

static uint32_t tip_left(const ChartTipPlace *place, uint32_t width) {
    uint32_t reach = place->half + tip_gap;
    if (place->centre + reach + width <= place->left + place->width) {
        return place->centre + reach;
    }
    return place->centre >= place->left + reach + width ? place->centre - reach - width : place->left;
}

static uint32_t tip_top(const ChartTipPlace *place, uint32_t height) {
    uint32_t wanted = chart_more(place->middle - chart_less(height / chart_halves, place->middle), place->top);
    uint32_t lowest = place->top + place->height - chart_less(height, place->height);
    return chart_less(wanted, lowest);
}

void chart_tip(SdkNode node, uint32_t mark, const ChartTipPlace *place) {
    uint32_t heading = chart_tip_heading(node, mark);
    SdkSize title = heading == sdk_slot_count ? 0 : sdk_text_size(node, heading, sdk_style_caption, sdk_pack_mask);
    TipExtent extent = extent_of(node, mark);
    uint32_t frame = tip_padding * chart_halves;
    uint32_t line = sdk_height(sdk_value_size(0, 0, sdk_style_body));
    uint32_t spare = place->height - chart_less(sdk_height(title) + frame, place->height);
    uint32_t room = chart_more(spare / chart_more(line, 1), 1);
    uint32_t rows = extent.count > room ? room - 1 : extent.count;
    uint32_t inner = chart_less(chart_more(sdk_width(title), rows_width(&extent)), place->width - chart_less(frame, place->width));
    uint32_t height = sdk_height(title) + line * chart_less(extent.count, room) + frame;
    SdkPoint corner = sdk_point(tip_left(place, inner + frame), tip_top(place, height));
    TipCard card = {sdk_left(corner) + tip_padding, sdk_top(corner) + tip_padding, inner, line, mark, rows, extent.count - rows};
    sdk_rect(corner, sdk_size(inner + frame, height), sdk_box_card);
    if (sdk_width(title) > 0) {
        sdk_text_draw_width(node, heading, sdk_point(card.left, card.top), sdk_style_caption | sdk_text_one_line | inner << sdk_text_width_shift);
    }
    tip_rows(node, &card, card.top + sdk_height(title));
}

void chart_tooltip(const ChartFrame *frame, const ChartPlot *plot) {
    SdkNode node = frame->node;
    chart_plot_target(frame, plot);
    uint32_t shown = chart_shown(node, plot);
    if (shown > 0) {
        uint32_t half = sdk_kind(node) == chart_bar_chart ? plot->width / (plot->count * chart_halves) : 0;
        uint32_t centre = chart_band_centre(plot, shown - 1) / chart_quarter;
        ChartTipPlace place = {plot->left, plot->top, plot->width, plot->height, centre, half, 0};
        chart_tip(node, shown - 1, &place);
    }
}
