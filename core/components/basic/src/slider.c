#include "parts.h"

enum {
    track_parts = 4,
    keyboard_parts = 100,
    range_limit = 536870912,
    scale_limit = 65535
};

typedef struct {
    int32_t low;
    int32_t high;
    int32_t step;
} SliderRange;

static int32_t bounded(int32_t value) {
    int32_t low = value < -range_limit ? -range_limit : value;
    return low > range_limit ? range_limit : low;
}

static uint32_t ratio(uint32_t part, uint32_t whole, uint32_t length) {
    uint32_t shift = 0;
    while (whole > scale_limit || length > scale_limit) {
        if (whole > scale_limit) {
            part >>= 1;
            whole >>= 1;
        } else {
            length >>= 1;
            shift++;
        }
    }
    return whole > 0 ? (part * length / whole) << shift : 0;
}

static SliderRange slider_range(SdkNode node) {
    SliderRange range = {bounded(sdk_number(node, jui_basic_slider_min)), bounded(sdk_number(node, jui_basic_slider_max)), 1};
    int32_t steps = sdk_number(node, jui_basic_slider_steps);
    int32_t span = range.high > range.low ? range.high - range.low : 0;
    range.high = range.low + span;
    range.step = steps > 0 && span / steps > 0 ? span / steps : 1;
    range.step = steps <= 0 && span / keyboard_parts > 1 ? span / keyboard_parts : range.step;
    return range;
}

static int32_t snapped(SdkNode node, SliderRange range, int32_t value) {
    int32_t clamped = value < range.low ? range.low : value;
    clamped = clamped > range.high ? range.high : clamped;
    if (sdk_number(node, jui_basic_slider_steps) <= 0) {
        return clamped;
    }
    int32_t offset = clamped - range.low;
    int32_t steps = (offset + range.step / basic_halves) / range.step;
    int32_t result = range.low + steps * range.step;
    return result > range.high ? result - range.step : result;
}

static uint32_t label_height(SdkNode node) {
    if (sdk_text_length(node, jui_basic_slider_label) == 0) {
        return 0;
    }
    return sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
}

SdkSize basic_slider_measure(SdkNode node, SdkSize max) {
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : basic_field_width;
    return sdk_size(width, label_height(node) + sdk_token(sdk_token_control_height));
}

static uint32_t thumb_left(SdkNode node, uint32_t usable) {
    SliderRange range = slider_range(node);
    int32_t value = snapped(node, range, sdk_number(node, jui_basic_slider_value)) - range.low;
    return ratio((uint32_t)value, (uint32_t)(range.high - range.low), usable);
}

static uint32_t thumb_box(SdkNode node) {
    uint32_t state = basic_states(node) | (sdk_state(node) != 0 ? sdk_variant_pressed : 0);
    return sdk_box_check_on | (state | basic_error(node, jui_basic_slider_checks)) << sdk_variant_shift;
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
    basic_disable(node, jui_basic_slider_disabled);
    if (above > 0) {
        sdk_text_draw(node, jui_basic_slider_label, point, sdk_style_caption | sdk_text_one_line);
    }
    paint_track(node, row, sdk_width(size));
    sdk_focus(node, row, sdk_size(sdk_width(size), sdk_token(sdk_token_control_height)));
    sdk_drag_area(node, row, sdk_size(sdk_width(size), sdk_token(sdk_token_control_height)));
    sdk_a11y(node, sdk_role_slider, jui_basic_slider_label);
    sdk_a11y_state(node, basic_error(node, jui_basic_slider_checks) != 0 ? sdk_a11y_invalid : 0, jui_basic_slider_value);
}

static uint32_t set_value(SdkNode node, int32_t value) {
    sdk_write_number(node, jui_basic_slider_value, snapped(node, slider_range(node), value));
    return 1;
}

static uint32_t pressed_at(SdkNode node, SdkPoint where) {
    SliderRange range = slider_range(node);
    uint32_t thumb = sdk_token(sdk_token_check_size);
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t usable = width > thumb ? width - thumb : 1;
    uint32_t left = sdk_left(where) > thumb / basic_halves ? sdk_left(where) - thumb / basic_halves : 0;
    uint32_t offset = ratio(left < usable ? left : usable, usable, (uint32_t)(range.high - range.low));
    sdk_set_state(node, 1);
    return set_value(node, range.low + (int32_t)offset);
}

static uint32_t key_value(SdkNode node, uint32_t key) {
    SliderRange range = slider_range(node);
    int32_t value = snapped(node, range, sdk_number(node, jui_basic_slider_value));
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
        return pressed_at(node, argument);
    }
    if (kind == sdk_event_release) {
        sdk_set_state(node, 0);
        return 1;
    }
    return kind == sdk_event_key ? key_value(node, argument) : 0;
}
