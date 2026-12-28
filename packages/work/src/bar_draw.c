#include "bar_draw.h"

#include "packages/shared/shared.h"

enum {
    cap_steps = 5,
    cap_middle = 3,
    cap_span = 6,
    cap_shift = 8
};

typedef struct {
    uint32_t flags;
    uint32_t left_x;
    uint32_t right_x;
    uint32_t top;
    uint32_t bottom;
    uint32_t middle_y;
    uint32_t radius;
} PathShape;

static const uint16_t cap_unit[4] = {0, 128, 222, 256};

static const uint8_t tone_tokens[shared_tone_count] = {
    sdk_token_color_primary,
    sdk_token_color_text_secondary,
    sdk_token_color_primary,
    sdk_token_color_success_text,
    sdk_token_color_warning_text,
    sdk_token_color_error,
};

uint32_t bar_tone_colour(uint32_t tone) {
    return sdk_token(tone_tokens[tone]);
}

void bar_put_unknown(void) {
    static const char unknown_word[] = "unknown";
    sdk_scratch_clear();
    for (uint32_t index = 0; unknown_word[index] != 0; index++) {
        (void)sdk_scratch_put((uint32_t)unknown_word[index]);
    }
}

static void cap_points(uint32_t center_x, uint32_t middle_y, uint32_t radius, bool left) {
    for (uint32_t step = 1; step <= cap_steps; step++) {
        uint32_t unit_x = step <= cap_middle ? step : cap_span - step;
        uint32_t unit_y = step < cap_middle ? cap_middle - step : step - cap_middle;
        uint32_t offset_x = radius * cap_unit[unit_x] >> cap_shift;
        uint32_t offset_y = radius * cap_unit[unit_y] >> cap_shift;
        uint32_t point_x = left ? center_x - offset_x : center_x + offset_x;
        bool below = left ? step < cap_middle : step > cap_middle;
        uint32_t point_y = below ? middle_y + offset_y : middle_y - offset_y;
        (void)sdk_path_point(sdk_point(point_x, point_y));
    }
}

void bar_pill_fill(const BarPill *pill, uint32_t colour) {
    uint32_t first = sdk_path_point(sdk_point(pill->left, pill->middle - pill->radius));
    (void)sdk_path_point(sdk_point(pill->right, pill->middle - pill->radius));
    cap_points(pill->right, pill->middle, pill->radius, false);
    (void)sdk_path_point(sdk_point(pill->right, pill->middle + pill->radius));
    (void)sdk_path_point(sdk_point(pill->left, pill->middle + pill->radius));
    cap_points(pill->left, pill->middle, pill->radius, true);
    sdk_fill(first, bar_pill_points, colour);
}

bool bar_number_known(SdkNode node, uint32_t slot) {
    return sdk_text_byte(node, sdk_figure(node, slot, 0, 0), 0) <= bar_ascii_max;
}

void bar_fill_box(const uint32_t *box, uint32_t colour) {
    uint32_t first = sdk_path_point(sdk_point(box[bar_rect_left] * sdk_path_unit, box[bar_rect_top] * sdk_path_unit));
    (void)sdk_path_point(sdk_point(box[bar_rect_right] * sdk_path_unit, box[bar_rect_bottom] * sdk_path_unit));
    sdk_fill(first, bar_pair_count, colour);
}

void bar_rounded_fill(const uint32_t *bar, uint32_t width, uint32_t colour) {
    uint32_t left = bar[bar_rect_left];
    uint32_t top = bar[bar_rect_top];
    uint32_t height = bar[bar_rect_bottom] - bar[bar_rect_top];
    if (width < height) {
        uint32_t middle_x = left * sdk_path_unit + width * bar_halves;
        BarPill pill = {middle_x, middle_x, top * sdk_path_unit + height * bar_halves, width * bar_halves};
        bar_pill_fill(&pill, colour);
        return;
    }
    uint32_t radius = height * bar_halves;
    BarPill pill = {left * sdk_path_unit + radius, (left + width) * sdk_path_unit - radius, top * sdk_path_unit + radius, radius};
    bar_pill_fill(&pill, colour);
}

void bar_dash(const uint32_t *bar, uint32_t overhang) {
    uint32_t width = bar[bar_rect_right] - bar[bar_rect_left];
    uint32_t height = bar[bar_rect_bottom] - bar[bar_rect_top];
    uint32_t dash_w = height * bar_halves;
    uint32_t dash_h = overhang > height ? height : overhang;
    dash_w = dash_w > width / bar_halves ? width / bar_halves : dash_w;
    uint32_t left = bar[bar_rect_left] + (width - dash_w) / bar_halves;
    uint32_t top = bar[bar_rect_top] + (height - dash_h) / bar_halves;
    uint32_t dash_box[4] = {left, top, left + dash_w, top + dash_h};
    bar_fill_box(dash_box, sdk_token(sdk_token_color_text_secondary));
}

static PathShape piece_shape(const BarBox *box, uint32_t flags) {
    uint32_t radius = box->height / bar_halves;
    uint32_t need = flags == (bar_round_left | bar_round_right) ? radius * bar_halves : radius;
    if ((flags & (bar_round_left | bar_round_right)) != 0 && box->width < need) {
        flags = 0;
    }
    uint32_t top = box->top * sdk_path_unit;
    uint32_t scaled = radius * sdk_path_unit;
    uint32_t left = box->left * sdk_path_unit + ((flags & bar_round_left) != 0 ? scaled : 0);
    uint32_t right = (box->left + box->width) * sdk_path_unit - ((flags & bar_round_right) != 0 ? scaled : 0);
    PathShape shape = {flags, left, right, top, (box->top + box->height) * sdk_path_unit, top + scaled, scaled};
    return shape;
}

static uint32_t piece_path(const BarBox *box, uint32_t flags, uint32_t *count) {
    PathShape shape = piece_shape(box, flags);
    uint32_t first = sdk_path_point(sdk_point(shape.left_x, shape.top));
    (void)sdk_path_point(sdk_point(shape.right_x, shape.top));
    if ((shape.flags & bar_round_right) != 0) {
        cap_points(shape.right_x, shape.middle_y, shape.radius, false);
    }
    (void)sdk_path_point(sdk_point(shape.right_x, shape.bottom));
    (void)sdk_path_point(sdk_point(shape.left_x, shape.bottom));
    if ((shape.flags & bar_round_left) != 0) {
        cap_points(shape.left_x, shape.middle_y, shape.radius, true);
    }
    *count = shape.flags == 0 ? bar_box_corners : (shape.flags == (bar_round_left | bar_round_right) ? bar_pill_points : bar_partial_points);
    return first;
}

void bar_piece_fill(const BarBox *box, uint32_t flags, uint32_t colour) {
    uint32_t left = box->left;
    uint32_t top = box->top;
    uint32_t right = left + box->width;
    uint32_t bottom = top + box->height;
    uint32_t bar[4] = {left, top, right, bottom};
    if (flags == 0 || (flags != (bar_round_left | bar_round_right) && box->width < box->height)) {
        bar_fill_box(bar, colour);
        return;
    }
    bar_rounded_fill(bar, box->width, colour);
    if (flags == (bar_round_left | bar_round_right)) {
        return;
    }
    uint32_t radius = box->height / bar_halves;
    bool left_round = (flags & bar_round_left) != 0;
    uint32_t side[4] = {left_round ? right - radius : left, top, left_round ? right : left + radius, bottom};
    bar_fill_box(side, colour);
}

void bar_piece_frame(const BarBox *box, uint32_t flags, uint32_t border, uint32_t colour) {
    if (box->width <= border * bar_halves || box->height <= border * bar_halves) {
        return;
    }
    BarBox inner = {box->left + border, box->top + border, box->width - border * bar_halves, box->height - border * bar_halves};
    uint32_t count = 0;
    uint32_t first = piece_path(&inner, flags, &count);
    uint32_t pen = border * bar_halves * sdk_path_unit;
    sdk_stroke(first, count, colour, pen | sdk_pen_closed);
}
