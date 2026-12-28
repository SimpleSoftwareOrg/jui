#include "split_bar.h"

#include <stdbool.h>

#include "bar_draw.h"
#include "catalog.h"
#include "packages/shared/shared.h"
#include "split_lay.h"

enum {
    min_width = 48,
    default_width = 240,
    min_height = 20,
    height_divisor = 2,
    min_border = 1,
    halves = 2
};

typedef struct {
    SdkPoint origin;
    uint32_t width;
    uint32_t height;
    uint32_t border;
    uint32_t count;
    bool any_known;
    SplitBox boxes[split_lay_max_pieces];
} SplitPaint;

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t split_height(void) {
    return larger(sdk_token(sdk_token_control_height) / height_divisor, min_height);
}

static bool read_piece(SdkNode child, SplitPiece *piece) {
    bool known = bar_number_known(child, work_split_part_length);
    bool has_start = bar_number_known(child, work_split_part_start);
    piece->known = known;
    piece->has_start = has_start;
    piece->length = known ? sdk_number(child, work_split_part_length) : 0;
    piece->start = has_start ? sdk_number(child, work_split_part_start) : 0;
    return known;
}

static uint32_t read_children(SdkNode node, SplitPiece *pieces, bool *any_known) {
    uint32_t count = sdk_child_count(node);
    count = count > split_lay_max_pieces ? split_lay_max_pieces : count;
    bool known = false;
    for (uint32_t i = 0; i < count; i++) {
        known = read_piece(sdk_child(node, i), &pieces[i]) || known;
    }
    *any_known = known;
    return count;
}

static SplitPaint make_view(SdkPoint origin, uint32_t width, uint32_t height, uint32_t border) {
    SplitPaint view = {0};
    view.origin = origin;
    view.width = width;
    view.height = height;
    view.border = border;
    return view;
}

static void paint_piece(SdkNode child, const SplitPaint *view, uint32_t index) {
    const SplitBox *box = &view->boxes[index];
    if (!box->drawn) {
        return;
    }
    uint32_t colour = bar_tone_colour(shared_tone(child, work_split_part_tone));
    BarBox piece = {sdk_left(view->origin) + box->left, sdk_top(view->origin), box->right - box->left, view->height};
    uint32_t flags = (box->round_left ? bar_round_left : 0) | (box->round_right ? bar_round_right : 0);
    if (sdk_number(child, work_split_part_framed) != 0) {
        bar_piece_frame(&piece, flags, view->border, colour);
        return;
    }
    bar_piece_fill(&piece, flags, colour);
}

static void paint_pieces(SdkNode node, const SplitPaint *view) {
    for (uint32_t i = 0; i < view->count; i++) {
        paint_piece(sdk_child(node, i), view, i);
    }
}

static void paint_unknown(const SplitPaint *view) {
    uint32_t left = sdk_left(view->origin);
    uint32_t top = sdk_top(view->origin);
    uint32_t bar[4] = {left, top, left + view->width, top + view->height};
    bar_dash(bar, view->border * halves);
}

static void expose_bar(SdkNode node, bool any_known) {
    sdk_a11y(node, sdk_role_group, work_split_bar_label);
    if (any_known) {
        sdk_a11y_state(node, 0, sdk_slot_count);
        return;
    }
    bar_put_unknown();
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

static void place_child(SdkNode node, const SplitPaint *view, uint32_t index) {
    SdkNode child = sdk_child(node, index);
    const SplitBox *box = &view->boxes[index];
    uint32_t left = box->drawn ? box->left : 0;
    uint32_t width = box->drawn ? box->right - box->left : view->width;
    SdkPoint origin = sdk_point(sdk_left(view->origin) + left, sdk_top(view->origin));
    sdk_place(child, origin, sdk_size(width, view->height));
    sdk_a11y(child, sdk_role_image, work_split_part_text);
}

static void place_children(SdkNode node, const SplitPaint *view) {
    for (uint32_t i = 0; i < view->count; i++) {
        place_child(node, view, i);
    }
}

static uint32_t run_split(SdkNode node, SdkPoint point, uint32_t width, bool paint) {
    uint32_t height = split_height();
    if (!paint) {
        return height;
    }
    uint32_t border = larger(sdk_token(sdk_token_border_width), min_border);
    SplitPiece pieces[split_lay_max_pieces];
    SplitPaint view = make_view(point, width, height, border);
    view.count = read_children(node, pieces, &view.any_known);
    split_lay(pieces, view.count, width, view.boxes);
    if (view.any_known) {
        paint_pieces(node, &view);
    } else {
        paint_unknown(&view);
    }
    expose_bar(node, view.any_known);
    place_children(node, &view);
    return height;
}

void work_split_bar_constrain(SdkNode node, SdkSize max) {
    (void)max;
    uint32_t count = sdk_child_count(node);
    for (uint32_t i = split_lay_max_pieces; i < count; i++) {
        sdk_hide(sdk_child(node, i));
    }
}

SdkSize work_split_bar_measure(SdkNode node, SdkSize max) {
    (void)node;
    uint32_t limit = sdk_width(max);
    uint32_t width = limit == sdk_pack_mask ? default_width : larger(limit, min_width);
    return sdk_size(width, split_height());
}

void work_split_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)run_split(node, point, sdk_width(size), true);
}

uint32_t work_split_bar_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}

void work_split_part_constrain(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
}

SdkSize work_split_part_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return 0;
}

void work_split_part_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)node;
    (void)point;
    (void)size;
}

uint32_t work_split_part_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    (void)kind;
    (void)argument;
    return 0;
}
