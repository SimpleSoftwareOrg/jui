#include "pie.h"

enum {
    turn_half = sdk_turn_whole / 2,
    turn_quarter = sdk_turn_whole / 4,
    fine = 16,
    unit = 4096
};

static const uint32_t bend = 2552;
static const uint32_t bend_more = 691;
static const uint32_t sine_shift = 6;
static const uint32_t arch_scale = 5;
static const uint32_t gap_pen = 16;
static const uint32_t tip_share = 75;
static const uint32_t share_scale = 1000;
static const uint32_t share_limit = 4194303;

static uint32_t eighth(uint32_t low, uint32_t high) {
    uint32_t ratio = low * unit / chart_more(high, 1);
    uint32_t bow = ratio * (unit - ratio) / unit;
    return ratio * chart_halves + bow * (bend + bend_more * ratio / unit) / unit;
}

static uint32_t fine_turn(int32_t across, int32_t down) {
    uint32_t wide = (uint32_t)(across < 0 ? -across : across);
    uint32_t tall = (uint32_t)(down < 0 ? -down : down);
    uint32_t turn = wide <= tall ? eighth(wide, tall) : turn_quarter * fine - eighth(tall, wide);
    turn = down > 0 ? turn_half * fine - turn : turn;
    return across < 0 ? (sdk_turn_whole * fine - turn) % (sdk_turn_whole * fine) : turn;
}

static int32_t sine(uint32_t turn) {
    uint32_t part = turn % turn_half;
    uint32_t arch = part * (turn_half - part) >> sine_shift;
    uint32_t height = fine * unit * arch / (arch_scale * (turn_half * turn_half >> sine_shift) - chart_quarter * arch);
    return turn % sdk_turn_whole < turn_half ? (int32_t)height : -(int32_t)height;
}

SdkPoint chart_pie_spoke(const ChartPie *pie, uint32_t turn, uint32_t reach) {
    int32_t across = (int32_t)reach * sine(turn) / unit;
    int32_t down = (int32_t)reach * sine(turn + turn_quarter) / unit;
    int32_t left = (int32_t)(sdk_left(pie->middle) * chart_quarter) + across;
    int32_t top = (int32_t)(sdk_top(pie->middle) * chart_quarter) - down;
    return sdk_point((uint32_t)(left > 0 ? left : 0), (uint32_t)(top > 0 ? top : 0));
}

static uint32_t legend_at(const ChartPie *pie, SdkPoint point) {
    bool beside = pie->legend_width > 0 && sdk_left(point) >= sdk_left(pie->legend) && sdk_top(point) >= sdk_top(pie->legend);
    uint32_t row = beside ? (sdk_top(point) - sdk_top(pie->legend)) / chart_more(pie->line, 1) : pie->listed;
    return row < pie->listed ? row + 1 : 0;
}

static uint32_t slice_at(const ChartPie *pie, uint32_t turn) {
    ChartSlice slice = {0};
    for (uint32_t index = 0; index < pie->count; index++) {
        chart_next_slice(pie, index, &slice);
        if (turn >= slice.start * fine && turn < (slice.start + slice.sweep) * fine) {
            return index + 1;
        }
    }
    return 0;
}

uint32_t chart_pie_at(const ChartPie *pie, SdkPoint point) {
    int32_t across = ((int32_t)sdk_left(point) - (int32_t)sdk_left(pie->middle)) * chart_quarter + chart_halves;
    int32_t down = ((int32_t)sdk_top(point) - (int32_t)sdk_top(pie->middle)) * chart_quarter + chart_halves;
    uint64_t distance = (uint64_t)((int64_t)across * across + (int64_t)down * down);
    uint64_t outer = (uint64_t)pie->radius * chart_quarter;
    if (distance > outer * outer || distance < (uint64_t)pie->inner * pie->inner) {
        return legend_at(pie, point);
    }
    return slice_at(pie, fine_turn(across, down));
}

static void gap(const ChartPie *pie, uint32_t turn) {
    uint32_t first = sdk_path_point(chart_pie_spoke(pie, turn, pie->inner));
    sdk_path_point(chart_pie_spoke(pie, turn, pie->radius * chart_quarter));
    sdk_stroke(first, chart_halves, sdk_token(sdk_token_color_background), gap_pen);
}

void chart_pie_gaps(const ChartPie *pie, const ChartSlice *slice) {
    if (slice->sweep > 0 && slice->sweep < sdk_turn_whole) {
        gap(pie, slice->start);
        gap(pie, slice->start + slice->sweep);
    }
}

void chart_pie_tip(const ChartPie *pie, uint32_t mark, SdkPoint point, SdkSize size) {
    ChartSlice slice = chart_slice_of(pie, mark);
    SdkPoint anchor = chart_pie_spoke(pie, slice.start + slice.sweep / chart_halves, pie->radius * chart_quarter * tip_share / chart_percent);
    uint32_t middle = sdk_top(anchor) / chart_quarter;
    ChartTipPlace place = {sdk_left(point), sdk_top(point), sdk_width(size), sdk_height(size), sdk_left(anchor) / chart_quarter, 0, middle};
    SdkPoint hover = sdk_hover_point(pie->node);
    bool hovers = hover != sdk_hover_none;
    if (hovers && pie->under && sdk_top(point + hover) >= sdk_top(pie->legend)) {
        place.height = sdk_top(pie->legend) - sdk_top(point);
    } else if (hovers && !pie->under && sdk_left(point + hover) >= sdk_left(pie->legend)) {
        place.width = pie->radius * chart_halves;
        place.centre = place.left;
        place.middle = middle > sdk_top(pie->middle) ? place.top : place.top + place.height;
    }
    chart_tip(pie->node, mark, &place);
}

int32_t chart_share(int64_t value, int64_t total) {
    uint32_t doubled = chart_ratio(value > 0 ? value : 0, total, share_limit, share_scale * chart_halves);
    return (int32_t)((doubled + 1) / chart_halves);
}

ChartTipRow chart_pie_row(SdkNode node, uint32_t mark, uint32_t order) {
    ChartTipRow row = {.node = node, .name = sdk_slot_count, .present = true};
    ChartPie pie = chart_pie_shares(node);
    if (order > 0) {
        row.share = chart_share(chart_known(node, chart_pie_chart_values, mark), pie.total);
        row.present = !chart_unknown(node, mark);
        return row;
    }
    ChartSlice slice = chart_slice_of(&pie, mark);
    row.name = chart_named(node, chart_pie_chart_labels, mark) ? chart_label(chart_pie_chart_labels, mark) : sdk_slot_count;
    row.colour = chart_pie_colour(&pie, &slice);
    row.slot = chart_pie_chart_values;
    row.item = mark + 1;
    row.format = chart_format(node, chart_pie_chart_decimals);
    return row;
}

static uint32_t next_shown(const ChartPie *pie, uint32_t from, uint32_t key) {
    bool back = key == sdk_key_left || key == sdk_key_end;
    uint32_t mark = from;
    for (uint32_t step = 0; step < pie->count; step++) {
        mark = back ? mark - 1 : mark + 1;
        if (mark == 0 || mark > pie->count) {
            return 0;
        }
        if (chart_known(pie->node, chart_pie_chart_values, mark - 1) > 0 || chart_unknown(pie->node, mark - 1)) {
            return mark;
        }
    }
    return 0;
}

static uint32_t moved_slice(const ChartPie *pie, uint32_t chosen, uint32_t key) {
    bool step = key == sdk_key_left || key == sdk_key_right;
    if (step && chosen > 0) {
        uint32_t found = next_shown(pie, chosen, key);
        return found == 0 ? chosen : found;
    }
    if (step || key == sdk_key_home) {
        return next_shown(pie, 0, sdk_key_right);
    }
    return key == sdk_key_end ? next_shown(pie, pie->count + 1, key) : 0;
}

uint32_t chart_pie_event(SdkNode node, uint32_t kind, uint32_t argument) {
    chart_follow(node);
    ChartPie pie = chart_pie_of(node, 0, sdk_child_size(node));
    if (pie.count == 0 || !chart_takes(kind)) {
        return 0;
    }
    uint32_t chosen = chart_selected(node, pie.count);
    uint32_t wanted = kind != sdk_event_key ? chart_pie_at(&pie, argument) : moved_slice(&pie, chosen, argument);
    return chart_label_event(node, kind, argument, (ChartPick){chosen, wanted});
}
