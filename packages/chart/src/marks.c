#include "parts.h"

enum {
    pending_shift = 16
};

uint32_t chart_selected(SdkNode node, uint32_t count) {
    uint32_t pinned = sdk_state(node) & chart_mark_cap;
    return pinned <= count ? pinned : 0;
}

uint32_t chart_places(SdkNode node) {
    return sdk_kind(node) == chart_heat_map ? chart_heat_columns(node) : 1;
}

static uint32_t place_name(SdkNode node, uint32_t slot, uint32_t place) {
    uint32_t index = place - 1;
    uint32_t each = chart_places(node);
    if (index >= chart_mark_cap || !chart_named(node, slot, index / each)) {
        return 0;
    }
    return (sdk_text_hash(node, chart_label(slot, index / each)) + index % each * chart_halves) | 1;
}

static uint32_t place_named(SdkNode node, uint32_t slot, uint32_t name, uint32_t place) {
    uint32_t each = chart_places(node);
    uint32_t last = chart_less(chart_more(place, sdk_list_count(node, slot) * each), chart_mark_cap);
    for (uint32_t step = 0; step <= last; step += each) {
        if (step < place && place_name(node, slot, place - step) == name) {
            return place - step;
        }
        if (place_name(node, slot, place + step) == name) {
            return place + step;
        }
    }
    return 0;
}

void chart_follow(SdkNode node) {
    uint32_t state = sdk_state(node);
    uint32_t pinned = state & chart_mark_cap;
    uint32_t name = sdk_mark(node);
    if (pinned > 0 && name != 0) {
        sdk_set_state(node, state - pinned + place_named(node, chart_frame_of(node, 0, 0).labels, name, pinned));
    }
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

static void slide_to(SdkNode node, uint32_t place) {
    bool finger = sdk_hover_point(node) == sdk_hover_none;
    if (place != 0 && (finger || place != sdk_state(node) >> pending_shift)) {
        sdk_set_state(node, place);
    }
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
    if (kind == sdk_event_drag) {
        slide_to(node, pick.wanted);
        return 1;
    }
    bool closes = argument == sdk_key_escape && pick.chosen > 0;
    if (pick.wanted == 0 && !closes) {
        return 0;
    }
    sdk_set_state(node, pick.wanted);
    return 1;
}

static uint32_t pressed_place(SdkNode node, uint32_t slot, uint32_t place) {
    uint32_t part = sdk_pressed_part();
    return part == 0 || place_name(node, slot, place) == 0 ? place : place_named(node, slot, part, place);
}

uint32_t chart_label_event(SdkNode node, uint32_t kind, uint32_t argument, ChartPick pick) {
    uint32_t slot = chart_frame_of(node, 0, 0).labels;
    if (kind == sdk_event_part) {
        uint32_t name = place_name(node, slot, pick.wanted);
        return name != 0 ? name : pick.wanted;
    }
    if (kind == sdk_event_press) {
        pick.wanted = pressed_place(node, slot, pick.wanted);
    }
    if (kind == sdk_event_release) {
        sdk_set_state(node, pick.chosen | pressed_place(node, slot, sdk_state(node) >> pending_shift) << pending_shift);
    }
    uint32_t done = chart_mark_event(node, kind, argument, pick);
    sdk_set_mark(node, place_name(node, slot, sdk_state(node) & chart_mark_cap));
    return done;
}

static void focus_ring(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
}

void chart_target(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    focus_ring(node, point, size);
}

void chart_plot_target(const ChartFrame *frame, const ChartPlot *plot) {
    SdkPoint corner = sdk_point(plot->left, plot->top);
    uint32_t right = sdk_left(frame->point) + sdk_width(frame->size);
    uint32_t bottom = sdk_top(frame->point) + sdk_height(frame->size);
    sdk_focus(frame->node, corner, sdk_size(right - chart_less(plot->left, right), bottom - chart_less(plot->top, bottom)));
    sdk_drag_area(frame->node, corner, sdk_size(plot->width, plot->height));
    focus_ring(frame->node, corner, sdk_size(plot->width, plot->height));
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

uint32_t chart_shown(SdkNode node, const ChartPlot *plot) {
    ChartFrame frame = chart_frame_of(node, 0, 0);
    SdkPoint point = sdk_hover_point(node);
    bool hovered = point != sdk_hover_none && plot->count > 0;
    return chart_mark_shown(node, plot->count, hovered ? chart_category_at(&frame, plot, point) : 0);
}

SdkPoint chart_event_point(const ChartPlot *plot, uint32_t kind, SdkPoint point) {
    if (kind != sdk_event_drag) {
        return point;
    }
    uint32_t left = sdk_left(point) - chart_less(plot->left, sdk_left(point));
    return sdk_point(left, sdk_top(point) - chart_less(plot->top, sdk_top(point)));
}

bool chart_takes(uint32_t kind) {
    return kind <= sdk_event_key || kind == sdk_event_part || kind == sdk_event_drag;
}

uint32_t chart_event(SdkNode node, uint32_t kind, uint32_t argument) {
    chart_follow(node);
    ChartFrame frame = chart_frame_of(node, 0, sdk_child_size(node));
    ChartPlot plot = chart_plot_of(&frame, chart_kind_scale(node));
    if (plot.count == 0 || !chart_takes(kind)) {
        return 0;
    }
    uint32_t chosen = chart_selected(node, plot.count);
    SdkPoint point = chart_event_point(&plot, kind, argument);
    uint32_t wanted = kind != sdk_event_key ? chart_category_at(&frame, &plot, point) : chart_moved(chosen, argument, plot.count);
    return chart_label_event(node, kind, argument, (ChartPick){chosen, wanted});
}
