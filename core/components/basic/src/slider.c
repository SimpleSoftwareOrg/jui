#include "parts.h"

enum { track_parts = 4 };

static uint32_t label_height(SdkNode node) {
    if (sdk_text_length(node, jui_basic_slider_label) == 0) {
        return 0;
    }
    return sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
}

SdkSize basic_slider_measure(SdkNode node, SdkSize max) {
    basic_mark_disabled(node, jui_basic_slider_disabled);
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : basic_field_width;
    return sdk_size(width, label_height(node) + sdk_token(sdk_token_control_height));
}

static uint32_t thumb_left(SdkNode node, uint32_t usable) {
    BasicRange range;
    basic_slider_range(node, &range);
    int32_t value = basic_slider_snapped(node, &range, sdk_number(node, jui_basic_slider_value)) - range.low;
    return basic_ratio((uint32_t)value, (uint32_t)(range.high - range.low), usable);
}

static uint32_t thumb_box(SdkNode node) {
    uint32_t state = basic_states(node) | (sdk_state(node) != 0 ? sdk_variant_pressed : 0);
    return sdk_box_check_on | (state | basic_error(node, jui_basic_slider_checks, jui_basic_slider_value)) << sdk_variant_shift;
}

static void paint_thumb(SdkNode node, SdkPoint corner, uint32_t thumb) {
    sdk_rect(corner, sdk_size(thumb, thumb), thumb_box(node));
    if (sdk_focus_visible(node) == 0) {
        return;
    }
    uint32_t ring = sdk_token(sdk_token_focus_width) * basic_halves;
    SdkPoint around = sdk_point(sdk_left(corner) - ring / basic_halves, sdk_top(corner) - ring / basic_halves);
    sdk_rect(around, sdk_size(thumb + ring, thumb + ring), sdk_box_focus_ring);
}

static void paint_track(SdkNode node, SdkPoint row, uint32_t width) {
    uint32_t thumb = sdk_token(sdk_token_check_size);
    uint32_t thick = thumb / track_parts > 1 ? thumb / track_parts : 1;
    uint32_t usable = width > thumb ? width - thumb : 0;
    uint32_t middle = sdk_top(row) + basic_centered(sdk_token(sdk_token_control_height), thick);
    uint32_t start = sdk_left(row) + thumb / basic_halves;
    uint32_t done = thumb_left(node, usable);
    sdk_rect(sdk_point(start, middle), sdk_size(usable, thick), sdk_box_divider);
    sdk_rect(sdk_point(start, middle), sdk_size(done, thick), sdk_box_button_primary);
    uint32_t top = sdk_top(row) + basic_centered(sdk_token(sdk_token_control_height), thumb);
    paint_thumb(node, sdk_point(sdk_left(row) + done, top), thumb);
}

void basic_slider_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t above = label_height(node);
    SdkPoint row = sdk_point(sdk_left(point), sdk_top(point) + above);
    basic_disable(node);
    if (above > 0) {
        sdk_text_draw(node, jui_basic_slider_label, point, sdk_style_caption | sdk_text_one_line);
    }
    paint_track(node, row, sdk_width(size));
    sdk_focus(node, row, sdk_size(sdk_width(size), sdk_token(sdk_token_control_height)));
    sdk_drag_area(node, row, sdk_size(sdk_width(size), sdk_token(sdk_token_control_height)));
    sdk_a11y(node, sdk_role_slider, jui_basic_slider_label);
    sdk_a11y_state(node, basic_error(node, jui_basic_slider_checks, jui_basic_slider_value) != 0 ? sdk_a11y_invalid : 0, jui_basic_slider_value);
}

static uint32_t set_value(SdkNode node, int32_t value) {
    BasicRange range;
    basic_slider_range(node, &range);
    sdk_write_number(node, jui_basic_slider_value, basic_slider_snapped(node, &range, value));
    return 1;
}

static int32_t value_at(SdkNode node, uint32_t left, uint32_t usable) {
    BasicRange range;
    basic_slider_range(node, &range);
    uint32_t halves = basic_ratio(left, usable, (uint32_t)(range.high - range.low) * basic_halves);
    bool half_is_whole = sdk_number(node, jui_basic_slider_steps) > 0 && range.step % basic_halves == 0;
    return range.low + (int32_t)((halves + (half_is_whole ? 0 : 1)) / basic_halves);
}

static uint32_t pressed_at(SdkNode node, uint32_t kind, SdkPoint where) {
    uint32_t thumb = sdk_token(sdk_token_check_size);
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t usable = width > thumb ? width - thumb : 1;
    uint32_t start = thumb_left(node, usable);
    if (kind == sdk_event_press || sdk_state(node) == 0) {
        uint32_t within = sdk_left(where) - start;
        sdk_set_state(node, 1 + (within < thumb ? within : thumb / basic_halves));
    }
    uint32_t held = sdk_state(node) - 1;
    uint32_t left = sdk_left(where) > held ? sdk_left(where) - held : 0;
    left = left < usable ? left : usable;
    return left == start ? 1 : set_value(node, value_at(node, left, usable));
}

static uint32_t key_value(SdkNode node, uint32_t key) {
    BasicRange range;
    basic_slider_range(node, &range);
    int32_t value = basic_slider_snapped(node, &range, sdk_number(node, jui_basic_slider_value));
    switch (key) {
    case sdk_key_left: return set_value(node, value - range.step);
    case sdk_key_right: return set_value(node, value + range.step);
    case sdk_key_home: return set_value(node, range.low);
    case sdk_key_end: return set_value(node, range.high);
    default: return 0;
    }
}

uint32_t basic_slider_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press || kind == sdk_event_drag) {
        return pressed_at(node, kind, argument);
    }
    if (kind == sdk_event_release) {
        sdk_set_state(node, 0);
        return 1;
    }
    return kind == sdk_event_key ? key_value(node, argument) : 0;
}
