#include "bar_draw.h"

#include "packages/shared/shared.h"

enum {
    halves = 2,
    box_corners = 4,
    pair_count = 2,
    pill_points = 14,
    half_points = 9,
    sine_scale = 222,
    circle_scale = 256,
    ascii_max = 127,
    rect_left = 0,
    rect_top = 1,
    rect_right = 2,
    rect_bottom = 3
};

typedef struct {
    uint32_t left;
    uint32_t right;
    uint32_t middle;
    uint32_t radius;
} Pill;

typedef struct {
    uint32_t left_q;
    uint32_t right_q;
    uint32_t top_q;
    uint32_t bottom_q;
    uint32_t middle_q;
    uint32_t radius_x;
    uint32_t half_x;
    uint32_t wide_x;
    uint32_t half_y;
    uint32_t wide_y;
} PieceGeom;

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

bool bar_number_known(SdkNode node, uint32_t slot) {
    return sdk_text_byte(node, sdk_figure(node, slot, 0, 0), 0) <= ascii_max;
}

void bar_put_unknown(void) {
    static const char unknown_word[] = "unknown";
    sdk_scratch_clear();
    for (uint32_t index = 0; unknown_word[index] != 0; index++) {
        (void)sdk_scratch_put((uint8_t)unknown_word[index]);
    }
}

void bar_fill_box(const uint32_t *box, uint32_t colour) {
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

void bar_rounded_fill(const uint32_t *bar, uint32_t width, uint32_t colour) {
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

void bar_dash(const uint32_t *bar, uint32_t overhang) {
    uint32_t width = bar[rect_right] - bar[rect_left];
    uint32_t height = bar[rect_bottom] - bar[rect_top];
    uint32_t dash_w = height * halves;
    uint32_t dash_h = overhang > height ? height : overhang;
    dash_w = dash_w > width / halves ? width / halves : dash_w;
    uint32_t left = bar[rect_left] + (width - dash_w) / halves;
    uint32_t top = bar[rect_top] + (height - dash_h) / halves;
    uint32_t dash_box[4] = {left, top, left + dash_w, top + dash_h};
    bar_fill_box(dash_box, sdk_token(sdk_token_color_text_secondary));
}

static uint32_t piece_point(uint32_t point_x, uint32_t point_y) {
    return sdk_path_point(sdk_point(point_x, point_y));
}

static PieceGeom piece_geom(const BarBox *box, uint32_t flags) {
    uint32_t left_q = box->left * sdk_path_unit;
    uint32_t top_q = box->top * sdk_path_unit;
    uint32_t width_q = box->width * sdk_path_unit;
    uint32_t radius_y = box->height * halves;
    uint32_t both = bar_round_left | bar_round_right;
    uint32_t limit = flags == both ? width_q / halves : width_q;
    uint32_t radius_x = radius_y < limit ? radius_y : limit;
    uint32_t middle_q = top_q + radius_y;
    uint32_t bottom_q = top_q + box->height * sdk_path_unit;
    return (PieceGeom){left_q, left_q + width_q, top_q, bottom_q, middle_q, radius_x, radius_x / halves,
                       radius_x * sine_scale / circle_scale, radius_y / halves, radius_y * sine_scale / circle_scale};
}

static uint32_t square_path(const BarBox *box) {
    uint32_t left_q = box->left * sdk_path_unit;
    uint32_t top_q = box->top * sdk_path_unit;
    uint32_t right_q = (box->left + box->width) * sdk_path_unit;
    uint32_t bottom_q = (box->top + box->height) * sdk_path_unit;
    uint32_t first = piece_point(left_q, top_q);
    (void)piece_point(right_q, top_q);
    (void)piece_point(right_q, bottom_q);
    (void)piece_point(left_q, bottom_q);
    return first;
}

static uint32_t left_piece_path(const PieceGeom *geom) {
    uint32_t center_x = geom->left_q + geom->radius_x;
    uint32_t first = piece_point(center_x, geom->top_q);
    (void)piece_point(geom->right_q, geom->top_q);
    (void)piece_point(geom->right_q, geom->bottom_q);
    (void)piece_point(center_x, geom->bottom_q);
    (void)piece_point(center_x - geom->half_x, geom->middle_q + geom->wide_y);
    (void)piece_point(center_x - geom->wide_x, geom->middle_q + geom->half_y);
    (void)piece_point(center_x - geom->radius_x, geom->middle_q);
    (void)piece_point(center_x - geom->wide_x, geom->middle_q - geom->half_y);
    (void)piece_point(center_x - geom->half_x, geom->middle_q - geom->wide_y);
    return first;
}

static uint32_t right_piece_path(const PieceGeom *geom) {
    uint32_t center_x = geom->right_q - geom->radius_x;
    uint32_t first = piece_point(geom->left_q, geom->top_q);
    (void)piece_point(center_x, geom->top_q);
    (void)piece_point(center_x + geom->half_x, geom->middle_q - geom->wide_y);
    (void)piece_point(center_x + geom->wide_x, geom->middle_q - geom->half_y);
    (void)piece_point(center_x + geom->radius_x, geom->middle_q);
    (void)piece_point(center_x + geom->wide_x, geom->middle_q + geom->half_y);
    (void)piece_point(center_x + geom->half_x, geom->middle_q + geom->wide_y);
    (void)piece_point(center_x, geom->bottom_q);
    (void)piece_point(geom->left_q, geom->bottom_q);
    return first;
}

static uint32_t both_piece_path(const PieceGeom *geom) {
    uint32_t left_x = geom->left_q + geom->radius_x;
    uint32_t right_x = geom->right_q - geom->radius_x;
    uint32_t first = piece_point(left_x, geom->top_q);
    (void)piece_point(right_x, geom->top_q);
    (void)piece_point(right_x + geom->half_x, geom->middle_q - geom->wide_y);
    (void)piece_point(right_x + geom->wide_x, geom->middle_q - geom->half_y);
    (void)piece_point(right_x + geom->radius_x, geom->middle_q);
    (void)piece_point(right_x + geom->wide_x, geom->middle_q + geom->half_y);
    (void)piece_point(right_x + geom->half_x, geom->middle_q + geom->wide_y);
    (void)piece_point(right_x, geom->bottom_q);
    (void)piece_point(left_x, geom->bottom_q);
    (void)piece_point(left_x - geom->half_x, geom->middle_q + geom->wide_y);
    (void)piece_point(left_x - geom->wide_x, geom->middle_q + geom->half_y);
    (void)piece_point(left_x - geom->radius_x, geom->middle_q);
    (void)piece_point(left_x - geom->wide_x, geom->middle_q - geom->half_y);
    (void)piece_point(left_x - geom->half_x, geom->middle_q - geom->wide_y);
    return first;
}

static uint32_t piece_path(const BarBox *box, uint32_t flags) {
    if (flags == 0) {
        return square_path(box);
    }
    PieceGeom geom = piece_geom(box, flags);
    if (flags == bar_round_left) {
        return left_piece_path(&geom);
    }
    if (flags == bar_round_right) {
        return right_piece_path(&geom);
    }
    return both_piece_path(&geom);
}

static uint32_t piece_count(uint32_t flags) {
    if (flags == 0) {
        return box_corners;
    }
    return flags == (bar_round_left | bar_round_right) ? pill_points : half_points;
}

void bar_piece_fill(const BarBox *box, uint32_t flags, uint32_t colour) {
    if (flags == (bar_round_left | bar_round_right)) {
        uint32_t bar[4] = {box->left, box->top, box->left + box->width, box->top + box->height};
        bar_rounded_fill(bar, box->width, colour);
        return;
    }
    if (flags == 0) {
        uint32_t bar[4] = {box->left, box->top, box->left + box->width, box->top + box->height};
        bar_fill_box(bar, colour);
        return;
    }
    uint32_t first = piece_path(box, flags);
    sdk_fill(first, piece_count(flags), colour);
}

static BarBox inset_box(const BarBox *box, uint32_t border) {
    uint32_t limit_x = box->width / halves;
    uint32_t limit_y = box->height / halves;
    uint32_t inset_x = border < limit_x ? border : limit_x;
    uint32_t inset_y = border < limit_y ? border : limit_y;
    return (BarBox){box->left + inset_x, box->top + inset_y, box->width - inset_x * halves, box->height - inset_y * halves};
}

void bar_piece_frame(const BarBox *box, uint32_t flags, uint32_t border, uint32_t colour) {
    if (box->width == 0 || box->height == 0) {
        return;
    }
    BarBox inner = inset_box(box, border);
    uint32_t first = piece_path(&inner, flags);
    uint32_t pen = border * halves * sdk_path_unit;
    sdk_stroke(first, piece_count(flags), colour, pen | sdk_pen_closed);
}
