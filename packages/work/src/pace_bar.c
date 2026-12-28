#include "pace_bar.h"

#include <stdbool.h>

#include "catalog.h"
#include "packages/shared/shared.h"

enum {
    min_width = 48,
    default_width = 240,
    scale_max = 1000,
    percent_unit = 10,
    decimal_base = 10,
    ascii_max = 127,
    halves = 2,
    bar_divisor = 4,
    min_bar_height = 6,
    min_border = 1,
    forecast_alpha = 0x38,
    alpha_bits = 8,
    goal_dash = 2,
    goal_gap = 2,
    pair_count = 2,
    box_corners = 4,
    pill_points = 14,
    sine_scale = 222,
    circle_scale = 256,
    flag_text = 1,
    flag_known = 2,
    flag_paint = 4,
    flag_bare = 8,
    rect_left = 0,
    rect_top = 1,
    rect_right = 2,
    rect_bottom = 3,
    info_style = sdk_style_caption | (sdk_tone_quiet << sdk_text_tone_shift)
};

typedef struct {
    uint32_t left;
    uint32_t right;
    uint32_t middle;
    uint32_t radius;
} Pill;

typedef struct {
    uint32_t info_slot;
    uint32_t label_width;
    uint32_t info_width;
    uint32_t info_top;
    uint32_t height;
} HeadLayout;

static const uint8_t tone_tokens[shared_tone_count] = {
    sdk_token_color_primary,
    sdk_token_color_text_secondary,
    sdk_token_color_primary,
    sdk_token_color_success_text,
    sdk_token_color_warning_text,
    sdk_token_color_error,
};

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t scaled_x(int32_t value, uint32_t width) {
    int32_t bounded = value < 0 ? 0 : (value > scale_max ? scale_max : value);
    return (uint32_t)bounded * width / scale_max;
}

static uint32_t marker_left(uint32_t bar_left, uint32_t width, int32_t value, uint32_t mark) {
    uint32_t offset = scaled_x(value, width);
    uint32_t half = mark / halves;
    uint32_t limit = width > mark ? width - mark : 0;
    offset = offset > half ? offset - half : 0;
    return bar_left + (offset > limit ? limit : offset);
}

static bool number_known(SdkNode node, uint32_t slot) {
    return sdk_text_byte(node, sdk_figure(node, slot, 0, 0), 0) <= ascii_max;
}

static void put_percent(int32_t value) {
    uint32_t percent = value <= 0 ? 0 : (uint32_t)value / percent_unit;
    uint32_t step = 1;
    sdk_scratch_clear();
    while (percent / step >= decimal_base) {
        step *= decimal_base;
    }
    while (step > 0) {
        (void)sdk_scratch_put('0' + percent / step % decimal_base);
        step /= decimal_base;
    }
    (void)sdk_scratch_put('%');
}

static void fill_box(const uint32_t *box, uint32_t colour) {
    uint32_t first = sdk_path_point(sdk_point(box[rect_left] * sdk_path_unit, box[rect_top] * sdk_path_unit));
    (void)sdk_path_point(sdk_point(box[rect_right] * sdk_path_unit, box[rect_bottom] * sdk_path_unit));
    sdk_fill(first, pair_count, colour);
}

static void pill_shape(const Pill *pill, uint32_t colour) {
    uint32_t wide = pill->radius * sine_scale / circle_scale;
    uint32_t half = pill->radius / halves;
    uint32_t first = sdk_path_point(sdk_point(pill->left, pill->middle - pill->radius));
    (void)sdk_path_point(sdk_point(pill->right, pill->middle - pill->radius));
    (void)sdk_path_point(sdk_point(pill->right + half, pill->middle - wide));
    (void)sdk_path_point(sdk_point(pill->right + wide, pill->middle - half));
    (void)sdk_path_point(sdk_point(pill->right + pill->radius, pill->middle));
    (void)sdk_path_point(sdk_point(pill->right + wide, pill->middle + half));
    (void)sdk_path_point(sdk_point(pill->right + half, pill->middle + wide));
    (void)sdk_path_point(sdk_point(pill->right, pill->middle + pill->radius));
    (void)sdk_path_point(sdk_point(pill->left, pill->middle + pill->radius));
    (void)sdk_path_point(sdk_point(pill->left - half, pill->middle + wide));
    (void)sdk_path_point(sdk_point(pill->left - wide, pill->middle + half));
    (void)sdk_path_point(sdk_point(pill->left - pill->radius, pill->middle));
    (void)sdk_path_point(sdk_point(pill->left - wide, pill->middle - half));
    (void)sdk_path_point(sdk_point(pill->left - half, pill->middle - wide));
    sdk_fill(first, pill_points, colour);
}

static void rounded_fill(const uint32_t *bar, uint32_t width, uint32_t colour) {
    uint32_t left = bar[rect_left];
    uint32_t top = bar[rect_top];
    uint32_t height = bar[rect_bottom] - bar[rect_top];
    if (width < height) {
        uint32_t middle_x = left * sdk_path_unit + width * halves;
        Pill pill = {middle_x, middle_x, top * sdk_path_unit + height * halves, width * halves};
        pill_shape(&pill, colour);
        return;
    }
    uint32_t radius = height * halves;
    Pill pill = {left * sdk_path_unit + radius, (left + width) * sdk_path_unit - radius, top * sdk_path_unit + radius, radius};
    pill_shape(&pill, colour);
}

static void track_fill(const uint32_t *bar, uint32_t height, uint32_t colour) {
    uint32_t radius = height * halves;
    uint32_t middle_y = bar[rect_top] * sdk_path_unit + radius;
    uint32_t first = sdk_path_point(sdk_point(bar[rect_left] * sdk_path_unit + radius, middle_y));
    (void)sdk_path_point(sdk_point(bar[rect_right] * sdk_path_unit - radius, middle_y));
    sdk_stroke(first, pair_count, colour, height * sdk_path_unit | (uint32_t)sdk_cap_round << sdk_pen_cap_shift);
}

static void draw_forecast(const uint32_t *box, uint32_t border, uint32_t colour) {
    fill_box(box, (colour >> alpha_bits << alpha_bits) | forecast_alpha);
    uint32_t inset = border * halves;
    uint32_t left_q = box[rect_left] * sdk_path_unit + inset;
    uint32_t top_q = box[rect_top] * sdk_path_unit + inset;
    uint32_t right_q = box[rect_right] * sdk_path_unit - inset;
    uint32_t bottom_q = box[rect_bottom] * sdk_path_unit - inset;
    right_q = right_q > left_q ? right_q : left_q;
    uint32_t first = sdk_path_point(sdk_point(left_q, top_q));
    (void)sdk_path_point(sdk_point(right_q, top_q));
    (void)sdk_path_point(sdk_point(right_q, bottom_q));
    (void)sdk_path_point(sdk_point(left_q, bottom_q));
    sdk_stroke(first, box_corners, colour, (border * sdk_path_unit) | sdk_pen_closed);
}

static void paint_markers(SdkNode node, const uint32_t *bar, uint32_t border) {
    uint32_t overhang = border * halves;
    uint32_t width = bar[rect_right] - bar[rect_left];
    uint32_t mark_top = bar[rect_top] - overhang;
    uint32_t mark_bottom = bar[rect_bottom] + overhang;
    uint32_t ink = sdk_token(sdk_token_color_text);
    if (number_known(node, work_pace_bar_goal)) {
        uint32_t goal_x = marker_left(bar[rect_left], width, sdk_number(node, work_pace_bar_goal), border) * sdk_path_unit + overhang;
        uint32_t first = sdk_path_point(sdk_point(goal_x, mark_top * sdk_path_unit));
        (void)sdk_path_point(sdk_point(goal_x, mark_bottom * sdk_path_unit));
        sdk_stroke(first, pair_count, ink, (border * sdk_path_unit) | (goal_dash << sdk_pen_dash_shift) | (goal_gap << sdk_pen_gap_shift));
    }
    if (number_known(node, work_pace_bar_due)) {
        uint32_t due_x = marker_left(bar[rect_left], width, sdk_number(node, work_pace_bar_due), overhang);
        uint32_t due_box[4] = {due_x, mark_top, due_x + overhang, mark_bottom};
        fill_box(due_box, ink);
    }
}

static void paint_dash(const uint32_t *bar, uint32_t overhang) {
    uint32_t width = bar[rect_right] - bar[rect_left];
    uint32_t height = bar[rect_bottom] - bar[rect_top];
    uint32_t dash_w = height * halves;
    uint32_t dash_h = overhang > height ? height : overhang;
    dash_w = dash_w > width / halves ? width / halves : dash_w;
    uint32_t left = bar[rect_left] + (width - dash_w) / halves;
    uint32_t top = bar[rect_top] + (height - dash_h) / halves;
    uint32_t dash_box[4] = {left, top, left + dash_w, top + dash_h};
    fill_box(dash_box, sdk_token(sdk_token_color_text_secondary));
}

static void paint_used(SdkNode node, const uint32_t *bar, uint32_t border, uint32_t colour) {
    uint32_t width = bar[rect_right] - bar[rect_left];
    uint32_t used = scaled_x(sdk_number(node, work_pace_bar_value), width);
    if (number_known(node, work_pace_bar_forecast)) {
        uint32_t end = scaled_x(sdk_number(node, work_pace_bar_forecast), width);
        if (end > used) {
            uint32_t cast_box[4] = {bar[rect_left] + used, bar[rect_top], bar[rect_left] + end, bar[rect_bottom]};
            draw_forecast(cast_box, border, colour);
        }
    }
    if (used > 0) {
        rounded_fill(bar, used, colour);
    }
}

static void paint_bar(SdkNode node, const uint32_t *bar, uint32_t border, uint32_t flags) {
    uint32_t height = bar[rect_bottom] - bar[rect_top];
    uint32_t colour = sdk_token(tone_tokens[shared_tone(node, work_pace_bar_tone)]);
    track_fill(bar, height, sdk_token(sdk_token_color_divider));
    if ((flags & flag_known) != 0) {
        paint_used(node, bar, border, colour);
    } else {
        paint_dash(bar, border * halves);
    }
    paint_markers(node, bar, border);
}

static void expose(SdkNode node, uint32_t flags) {
    static const char unknown_word[] = "unknown";
    if ((flags & flag_bare) != 0) {
        return;
    }
    sdk_a11y(node, sdk_role_progressbar, work_pace_bar_label);
    if ((flags & flag_known) == 0) {
        sdk_scratch_clear();
        for (uint32_t index = 0; unknown_word[index] != 0; index++) {
            (void)sdk_scratch_put((uint8_t)unknown_word[index]);
        }
        sdk_a11y_state(node, 0, sdk_ref_scratch);
        if ((flags & flag_text) != 0) {
            sdk_a11y_description(node, work_pace_bar_text);
        }
        return;
    }
    sdk_a11y_state(node, 0, (flags & flag_text) != 0 ? work_pace_bar_text : sdk_ref_scratch);
}

static uint32_t stacked_top(SdkNode node, SdkSize label_one, uint32_t width, uint32_t gap_half) {
    return label_one != 0 ? sdk_height(sdk_text_size(node, work_pace_bar_label, sdk_style_caption, width)) + gap_half : 0;
}

static uint32_t info_wrapped_h(SdkNode node, uint32_t slot, uint32_t width, bool has_info) {
    return has_info ? sdk_height(sdk_text_size(node, slot, info_style, width)) : 0;
}

static bool fits_beside(SdkSize label_one, SdkSize info_one, uint32_t width) {
    return label_one != 0 && info_one != 0 && sdk_width(label_one) + sdk_token(sdk_token_gap) + sdk_width(info_one) <= width;
}

static HeadLayout lay_head(SdkNode node, uint32_t width, uint32_t flags) {
    if ((flags & flag_bare) != 0) {
        return (HeadLayout){0};
    }
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t slot = (flags & flag_text) != 0 ? work_pace_bar_text : sdk_ref_scratch;
    bool has_info = (flags & (flag_text | flag_known)) != 0;
    SdkSize label_one = sdk_text_size(node, work_pace_bar_label, sdk_style_caption, sdk_pack_mask);
    SdkSize info_one = has_info ? sdk_text_size(node, slot, info_style, sdk_pack_mask) : 0;
    if (fits_beside(label_one, info_one, width)) {
        uint32_t beside = width - gap - sdk_width(info_one);
        return (HeadLayout){slot, beside, sdk_width(info_one), 0, larger(sdk_height(label_one), sdk_height(info_one)) + gap};
    }
    uint32_t top = stacked_top(node, label_one, width, has_info ? gap / halves : 0);
    uint32_t height = top + info_wrapped_h(node, slot, width, has_info);
    return (HeadLayout){slot, label_one != 0 ? width : 0, has_info ? width : 0, top, height + gap};
}

static void draw_head(SdkNode node, SdkPoint point, uint32_t width, const HeadLayout *head) {
    if (head->label_width > 0) {
        sdk_text_draw_width(node, work_pace_bar_label, point, sdk_style_caption | (head->label_width << sdk_text_width_shift));
    }
    if (head->info_width > 0) {
        SdkPoint info_at = sdk_point(sdk_left(point) + width - head->info_width, sdk_top(point) + head->info_top);
        sdk_text_draw_width(node, head->info_slot, info_at, info_style | (head->info_width << sdk_text_width_shift));
    }
}

static uint32_t pace_flags(SdkNode node) {
    uint32_t known = number_known(node, work_pace_bar_value) ? flag_known : 0;
    if (sdk_text_length(node, work_pace_bar_text) > 0) {
        return known | flag_text;
    }
    return sdk_text_length(node, work_pace_bar_label) > 0 ? known : known | flag_bare;
}

static uint32_t run_pace(SdkNode node, SdkPoint point, uint32_t width, uint32_t paint) {
    uint32_t border = larger(sdk_token(sdk_token_border_width), min_border);
    uint32_t overhang = border * halves;
    uint32_t flags = paint | pace_flags(node);
    uint32_t bar_height = (flags & flag_bare) != 0 ? min_bar_height : larger(sdk_token(sdk_token_control_height) / bar_divisor, min_bar_height);
    if ((flags & (flag_text | flag_known)) == flag_known) {
        put_percent(sdk_number(node, work_pace_bar_value));
    }
    HeadLayout layout = lay_head(node, width, flags);
    if (paint != 0) {
        draw_head(node, point, width, &layout);
        uint32_t top = sdk_top(point) + layout.height + overhang;
        uint32_t bar[4] = {sdk_left(point), top, sdk_left(point) + width, top + bar_height};
        paint_bar(node, bar, border, flags);
        expose(node, flags);
    }
    return layout.height + overhang * halves + bar_height;
}

void work_pace_bar_constrain(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
}

SdkSize work_pace_bar_measure(SdkNode node, SdkSize max) {
    uint32_t limit = sdk_width(max);
    uint32_t width = limit == sdk_pack_mask ? default_width : larger(limit, min_width);
    return sdk_size(width, run_pace(node, 0, width, 0));
}

void work_pace_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)run_pace(node, point, sdk_width(size), flag_paint);
}

uint32_t work_pace_bar_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}
