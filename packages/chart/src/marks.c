#include "parts.h"

enum {
    pending_shift = 16
};

uint32_t chart_selected(SdkNode node, uint32_t count) {
    uint32_t pinned = sdk_state(node) & chart_mark_cap;
    return pinned <= count ? pinned : 0;
}

uint32_t chart_mark_shown(SdkNode node, uint32_t count, uint32_t under) {
    return under > 0 ? under : chart_selected(node, count);
}

uint32_t chart_mark_aside(SdkNode node, uint32_t count, uint32_t shown) {
    uint32_t pinned = chart_selected(node, count);
    return pinned == shown ? 0 : pinned;
}

static uint32_t released(uint32_t chosen, uint32_t pending, bool inside) {
    if (!inside || pending == 0) {
        return chosen;
    }
    return pending == chosen ? 0 : pending;
}

uint32_t chart_mark_event(SdkNode node, uint32_t kind, uint32_t argument, ChartPick pick) {
    if (kind == sdk_event_press) {
        sdk_set_state(node, pick.chosen | pick.wanted << pending_shift);
        return 1;
    }
    if (kind == sdk_event_release) {
        sdk_set_state(node, released(pick.chosen, sdk_state(node) >> pending_shift, argument != 0));
        return 1;
    }
    bool closes = argument == sdk_key_escape && pick.chosen > 0;
    if (pick.wanted == 0 && !closes) {
        return 0;
    }
    sdk_set_state(node, pick.wanted);
    return 1;
}

void chart_target(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
}

uint32_t chart_moved(uint32_t chosen, uint32_t key, uint32_t count) {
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

static uint32_t category_at(SdkPoint point, const ChartPlot *plot) {
    return chart_less(sdk_left(point) * plot->count / chart_more(plot->width, 1), plot->count - 1) + 1;
}

uint32_t chart_shown(SdkNode node, const ChartPlot *plot) {
    SdkPoint point = sdk_hover_point(node);
    bool hovered = point != sdk_hover_none && plot->count > 0;
    return chart_mark_shown(node, plot->count, hovered ? category_at(point, plot) : 0);
}

uint32_t chart_event(SdkNode node, uint32_t kind, uint32_t argument) {
    ChartFrame frame = chart_frame_of(node, 0, sdk_child_size(node));
    ChartPlot plot = chart_plot_of(&frame, chart_kind_scale(node));
    if (plot.count == 0 || kind > sdk_event_key) {
        return 0;
    }
    uint32_t chosen = chart_selected(node, plot.count);
    uint32_t wanted = kind == sdk_event_press ? category_at(argument, &plot) : chart_moved(chosen, argument, plot.count);
    return chart_mark_event(node, kind, argument, (ChartPick){chosen, wanted});
}
