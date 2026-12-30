#include "pie.h"

enum {
    total_looks = 4
};

static const uint32_t pie_gap = 12;
static const uint32_t legend_gap = 6;
static const uint32_t pie_lines = 2;
static const uint32_t donut_share = 60;
static const uint32_t figure_share = 75;
static const uint32_t total_limit = 524287;
static const uint32_t start_turn = 3072;
static const uint32_t rest_gap = 4;
static const uint32_t known_turns = 3072;
static const uint32_t gap_turn = 3584;

int64_t chart_pie_total(SdkNode node) {
    int64_t total = 0;
    uint32_t count = chart_less(sdk_list_count(node, chart_pie_chart_values), chart_mark_cap);
    for (uint32_t index = 0; index < count; index++) {
        int64_t value = chart_known(node, chart_pie_chart_values, index);
        total = chart_sum(total, value > 0 ? value : 0);
    }
    return total;
}

static uint32_t words_width(SdkNode node, uint32_t index) {
    return chart_unknown(node, index) ? legend_gap + sdk_width(sdk_text_size(node, chart_unknown_words(node), sdk_style_caption, sdk_pack_mask)) : 0;
}

static uint32_t legend_width(SdkNode node, uint32_t count) {
    uint32_t widest = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t width = sdk_width(sdk_item_size(node, sdk_point(chart_pie_chart_labels, index), sdk_style_caption));
        widest = chart_more(widest, width > 0 ? width + words_width(node, index) : 0);
    }
    return widest > 0 ? widest + chart_swatch * chart_halves + legend_gap + pie_gap : 0;
}

static void legend_more(const ChartPie *pie, uint32_t text_left) {
    uint32_t colour = sdk_token(sdk_token_color_text_secondary);
    uint32_t top = sdk_top(pie->legend) + pie->line * pie->listed;
    uint32_t across = (sdk_left(pie->legend) + chart_swatch) * chart_quarter;
    uint32_t down = (top + pie->line / chart_halves) * chart_quarter;
    uint32_t arm = chart_swatch * chart_quarter;
    uint32_t half = chart_quarter / chart_halves;
    chart_block(sdk_point(across - arm, down - half), sdk_point(across + arm, down + half), colour);
    chart_block(sdk_point(across - half, down - arm), sdk_point(across + half, down + arm), colour);
    sdk_value_draw((int32_t)(pie->count - pie->listed), 0, sdk_point(text_left, top), sdk_style_caption);
}

static void legend_name(SdkNode node, uint32_t index, SdkPoint point, uint32_t wide) {
    uint32_t item = sdk_point(chart_pie_chart_labels, index);
    uint32_t words = chart_less(words_width(node, index), wide);
    uint32_t name = chart_less(sdk_width(sdk_item_size(node, item, sdk_style_caption)), wide - words);
    if (words == 0) {
        sdk_item_draw(node, item, point, sdk_style_caption | wide << sdk_text_width_shift);
        return;
    }
    if (name > 0) {
        sdk_item_draw(node, item, point, sdk_style_caption | name << sdk_text_width_shift);
    }
    uint32_t style = sdk_style_caption | sdk_text_one_line | chart_more(words - chart_less(legend_gap, words), 1) << sdk_text_width_shift;
    sdk_text_draw_width(node, chart_unknown_words(node), sdk_point(sdk_left(point) + name + legend_gap, sdk_top(point)), style);
}

static void pie_legend(const ChartPie *pie) {
    uint32_t left = sdk_left(pie->legend);
    uint32_t text_left = left + chart_swatch * chart_halves + legend_gap;
    ChartSlice slice = {0};
    for (uint32_t index = 0; index < pie->listed && pie->legend_width > 0; index++) {
        chart_next_slice(pie, index, &slice);
        uint32_t top = sdk_top(pie->legend) + pie->line * index;
        uint32_t middle = (top + pie->line / chart_halves) * chart_quarter;
        chart_disc((left + chart_swatch) * chart_quarter, middle, chart_swatch, chart_pie_colour(pie, &slice));
        uint32_t wide = pie->legend_width - chart_less(text_left - left + pie_gap, pie->legend_width);
        if (wide > 0) {
            legend_name(pie->node, index, sdk_point(text_left, top), wide);
        }
    }
    if (pie->listed < pie->count && pie->legend_width > 0) {
        legend_more(pie, text_left);
    }
}

void chart_next_slice(const ChartPie *pie, uint32_t index, ChartSlice *slice) {
    int64_t value = chart_known(pie->node, chart_pie_chart_values, index);
    slice->order += slice->sweep > 0 ? 1 : 0;
    slice->start = chart_ratio(slice->done, pie->total, total_limit, pie->turns);
    slice->done = chart_sum(slice->done, value > 0 ? value : 0);
    slice->sweep = chart_ratio(slice->done, pie->total, total_limit, pie->turns) - slice->start;
}

ChartSlice chart_slice_of(const ChartPie *pie, uint32_t index) {
    ChartSlice slice = {0};
    for (uint32_t before = 0; before <= index; before++) {
        chart_next_slice(pie, before, &slice);
    }
    return slice;
}

uint32_t chart_pie_colour(const ChartPie *pie, const ChartSlice *slice) {
    return slice->sweep > 0 ? chart_slice_colour(slice->order, pie->drawn) : sdk_token(sdk_token_color_text_secondary);
}

static void draw_slice(const ChartPie *pie, const ChartSlice *slice) {
    SdkPoint centre = sdk_point(sdk_left(pie->middle) * chart_quarter, sdk_top(pie->middle) * chart_quarter);
    if (slice->sweep > 0) {
        uint32_t turns = sdk_point((slice->start + start_turn) % sdk_turn_whole, slice->sweep);
        sdk_arc(centre, sdk_point(pie->radius * chart_quarter, pie->inner), turns, chart_pie_colour(pie, slice));
    }
}

static void slices(const ChartPie *pie) {
    ChartSlice slice = {0};
    for (uint32_t index = 0; index < pie->count; index++) {
        chart_next_slice(pie, index, &slice);
        draw_slice(pie, &slice);
    }
}

static void open_part(const ChartPie *pie) {
    uint32_t outer = pie->radius * chart_quarter;
    if (pie->partly && !chart_nothing_known(pie->node)) {
        chart_unknown_spot(pie->node, chart_pie_spoke(pie, gap_turn, (pie->inner + outer) / chart_halves), (outer - pie->inner) / chart_quarter);
    }
}

static uint32_t figure_height(uint32_t style) {
    return sdk_token(style == sdk_style_caption ? sdk_token_font_size_caption : sdk_token_font_size_body) * figure_share / chart_percent;
}

static SdkSize rest_size(const ChartPie *pie) {
    return sdk_text_size(pie->node, chart_unknown_rest(), pie->total_style, sdk_pack_mask);
}

static uint32_t total_width(const ChartPie *pie) {
    uint32_t width = sdk_width(sdk_value_size(pie->total, pie->total_format, pie->total_style));
    return pie->partly ? width + rest_gap + sdk_width(rest_size(pie)) : width;
}

static bool total_fits(ChartPie *pie, uint32_t hole) {
    static const uint32_t styles[total_looks] = {sdk_style_strong, sdk_style_strong, sdk_style_body, sdk_style_caption};
    uint32_t format = chart_format(pie->node, chart_pie_chart_decimals);
    for (uint32_t look = 0; look < total_looks; look++) {
        pie->total_style = styles[look];
        pie->total_format = look == 0 ? format : format | sdk_format_compact;
        uint64_t across = total_width(pie);
        uint64_t down = pie->below ? 0 : figure_height(pie->total_style);
        if (across * across + down * down <= (uint64_t)hole * hole) {
            return true;
        }
    }
    return false;
}

static void place_pie(ChartPie *pie, SdkPoint point, SdkSize size, uint32_t under) {
    uint32_t tall = sdk_height(size) - chart_less(under, sdk_height(size));
    uint32_t room = sdk_width(size) - chart_less(pie->legend_width, sdk_width(size));
    pie->radius = chart_less(room, tall) / chart_halves;
    pie->inner = pie->donut ? pie->radius * chart_quarter * donut_share / chart_percent : 0;
    pie->middle = sdk_point(sdk_left(point) + pie->radius, sdk_top(point) + tall / chart_halves);
}

ChartPie chart_pie_shares(SdkNode node) {
    ChartPie pie = {.node = node, .count = chart_less(sdk_list_count(node, chart_pie_chart_values), chart_mark_cap)};
    pie.total = chart_pie_total(node);
    pie.partly = chart_unknown_parts(node) > 0;
    pie.turns = pie.partly ? known_turns : sdk_turn_whole;
    pie.drawn = chart_slice_of(&pie, pie.count).order;
    return pie;
}

static ChartPie pie_named(SdkNode node) {
    ChartPie pie = chart_pie_shares(node);
    pie.line = chart_caption_line();
    pie.legend_width = legend_width(node, pie.count);
    return pie;
}

static uint32_t legend_most(const ChartPie *pie, uint32_t width) {
    return width - chart_less(width / chart_halves, pie->line * pie_lines);
}

static uint32_t legend_rows(const ChartPie *pie, uint32_t height) {
    uint32_t room = height + pie->line / chart_quarter;
    return chart_less(pie->count, chart_more(room / chart_more(pie->line, 1), 1));
}

static uint32_t legend_under(const ChartPie *pie, SdkSize wanted) {
    bool cut = pie->legend_width > legend_most(pie, sdk_width(wanted));
    return cut ? pie_gap + pie->line * legend_rows(pie, sdk_height(wanted)) : 0;
}

static SdkSize wanted_size(SdkNode node, SdkSize max) {
    return chart_measure(node, sdk_size(sdk_width(max), 0));
}

static uint32_t pie_across(SdkSize wanted) {
    return chart_less(sdk_width(wanted), sdk_height(wanted));
}

SdkSize chart_pie_measure(SdkNode node, SdkSize max) {
    ChartPie pie = pie_named(node);
    SdkSize wanted = wanted_size(node, max);
    uint32_t under = legend_under(&pie, wanted);
    uint32_t tall = under > 0 ? chart_more(pie_across(wanted) + under, sdk_height(wanted)) : sdk_height(wanted);
    return sdk_size(sdk_width(wanted), chart_less(tall, sdk_height(max) > 0 ? sdk_height(max) : sdk_pack_mask));
}

static uint32_t room_under(const ChartPie *pie, SdkSize size) {
    SdkSize wanted = wanted_size(pie->node, size);
    uint32_t under = legend_under(pie, wanted);
    uint32_t least = chart_less(pie_across(wanted), sdk_height(size) / chart_halves);
    return under + least <= sdk_height(size) ? under : 0;
}

static void place_legend(ChartPie *pie, SdkPoint point, SdkSize size, uint32_t under) {
    uint32_t rows = legend_rows(pie, under > 0 ? under - pie_gap : sdk_height(size));
    uint32_t centre = sdk_top(point) + sdk_height(size) / chart_halves;
    uint32_t beside = chart_less(sdk_width(size) - chart_less(pie->legend_width, sdk_width(size)), sdk_height(size));
    pie->listed = rows < pie->count ? rows - 1 : rows;
    pie->legend = sdk_point(sdk_left(point) + beside + pie_gap, centre - chart_less(pie->line * rows / chart_halves, centre));
    if (under > 0) {
        pie->under = true;
        pie->legend = sdk_point(sdk_left(point), sdk_top(point) + sdk_height(size) + pie_gap);
        pie->legend_width = sdk_width(size) + pie_gap;
    }
}

ChartPie chart_pie_of(SdkNode node, SdkPoint point, SdkSize size) {
    ChartPie pie = pie_named(node);
    uint32_t under = room_under(&pie, size);
    uint32_t tall = sdk_height(size) - under;
    SdkSize space = sdk_size(sdk_width(size), under > 0 ? chart_less(tall, sdk_width(size)) : tall);
    pie.donut = sdk_number(node, chart_pie_chart_donut) != 0;
    pie.legend_width = under > 0 ? 0 : chart_less(pie.legend_width, legend_most(&pie, sdk_width(size)));
    place_pie(&pie, point, space, 0);
    if (pie.donut && !total_fits(&pie, pie.inner * chart_halves / chart_quarter)) {
        pie.below = true;
        place_pie(&pie, point, space, sdk_height(sdk_value_size(0, 0, sdk_style_strong)));
        (void)total_fits(&pie, chart_less(sdk_width(space) - pie.legend_width, sdk_height(space)));
    }
    place_legend(&pie, point, space, under);
    return pie;
}

static void draw_total(const ChartPie *pie, uint32_t left_edge) {
    SdkSize text = sdk_value_size(pie->total, pie->total_format, pie->total_style);
    uint32_t centre = sdk_left(pie->middle);
    uint32_t left = chart_more(centre - chart_less(total_width(pie) / chart_halves, centre), left_edge);
    uint32_t half = chart_less(sdk_height(text) / chart_halves, sdk_top(pie->middle));
    uint32_t top = pie->below ? sdk_top(pie->middle) + pie->radius : sdk_top(pie->middle) - half;
    sdk_value_draw(pie->total, pie->total_format, sdk_point(left, top), pie->total_style);
    if (pie->partly) {
        SdkPoint after = sdk_point(left + sdk_width(text) + rest_gap, top);
        sdk_text_draw_width(pie->node, chart_unknown_rest(), after, pie->total_style | sdk_text_one_line | sdk_text_uncut);
    }
}

static uint32_t hovered(const ChartPie *pie, SdkPoint point) {
    SdkPoint hover = sdk_hover_point(pie->node);
    return hover == sdk_hover_none ? 0 : chart_pie_at(pie, sdk_point(sdk_left(point) + sdk_left(hover), sdk_top(point) + sdk_top(hover)));
}

static void mark_slice(const ChartPie *pie, uint32_t mark) {
    if (mark > 0) {
        ChartSlice slice = chart_slice_of(pie, mark - 1);
        chart_pie_gaps(pie, &slice);
        draw_slice(pie, &slice);
    }
}

static void pie_middle(const ChartPie *pie, uint32_t left_edge) {
    if (chart_nothing_known(pie->node)) {
        SdkPoint corner = sdk_point(sdk_left(pie->middle) - pie->radius, sdk_top(pie->middle) - pie->radius);
        chart_unknown_middle(pie->node, corner, sdk_size(pie->radius * chart_halves, pie->radius * chart_halves));
    } else if (pie->donut) {
        draw_total(pie, left_edge);
    }
}

void chart_pie_paint(SdkNode node, SdkPoint point, SdkSize size) {
    chart_follow(node);
    ChartPie pie = chart_pie_of(node, point, size);
    uint32_t shown = chart_mark_shown(node, pie.count, hovered(&pie, point));
    slices(&pie);
    open_part(&pie);
    mark_slice(&pie, chart_mark_aside(node, pie.count, shown));
    mark_slice(&pie, shown);
    pie_middle(&pie, sdk_left(point));
    chart_expose_pie(node, chart_selected(node, pie.count));
    if (pie.donut && ((pie.total_format & sdk_format_compact) != 0 || pie.partly) && !chart_nothing_known(node)) {
        chart_expose_total(node, pie.total);
    }
    pie_legend(&pie);
    chart_target(node, point, size);
    if (shown > 0) {
        chart_pie_tip(&pie, shown - 1, point, size);
    }
}
