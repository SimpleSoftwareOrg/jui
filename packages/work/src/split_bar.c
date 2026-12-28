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
    SplitBox *boxes;
    SdkPoint origin;
    uint32_t width;
    uint32_t height;
    uint32_t border;
    uint8_t count;
    bool any_known;
} SplitPaint;

static SplitBox split_boxes[split_lay_max_pieces];

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t split_height(void) {
    return larger(sdk_token(sdk_token_control_height) / height_divisor, min_height);
}

static bool read_piece(SdkNode child, SplitPiece *piece) {
    piece->known = bar_number_known(child, work_split_part_length);
    piece->length = sdk_number(child, work_split_part_length);
    piece->start = sdk_number(child, work_split_part_start);
    piece->has_start = piece->start > 0;
    return piece->known;
}

static uint8_t read_children(SdkNode node, SplitPiece *pieces, bool *any_known) {
    uint32_t total = sdk_child_count(node);
    uint8_t count = 0;
    bool known = false;
    for (uint8_t i = 0; i < total && i < split_lay_max_pieces; i++) {
        known = read_piece(sdk_child(node, i), &pieces[i]) || known;
        count += 1;
    }
    *any_known = known;
    return count;
}

static void paint_piece(SdkNode child, const SplitPaint *view, const SplitBox *box) {
    uint32_t colour = bar_tone_colour(shared_tone(child, work_split_part_tone));
    uint32_t box_left = split_box_left(box);
    uint32_t box_right = split_box_right(box);
    BarBox piece = {sdk_left(view->origin) + box_left, sdk_top(view->origin), box_right - box_left, view->height};
    uint32_t flags = (box->flags >> 1) & (bar_round_left | bar_round_right);
    if (sdk_number(child, work_split_part_framed) != 0) {
        bar_piece_frame(&piece, flags, view->border, colour);
        return;
    }
    bar_piece_fill(&piece, flags, colour);
}

static void paint_unknown(const SplitPaint *view) {
    uint32_t left = sdk_left(view->origin);
    uint32_t top = sdk_top(view->origin);
    uint32_t bar[4] = {left, top, left + view->width, top + view->height};
    bar_dash(bar, view->border * halves);
}

static void expose_bar(SdkNode node, bool any_known) {
    sdk_a11y(node, sdk_role_group, work_split_bar_label);
    if (!any_known) {
        bar_put_unknown();
        sdk_a11y_state(node, 0, sdk_ref_scratch);
    }
}

static void finish_children(SdkNode node, const SplitPaint *view) {
    for (uint32_t i = 0; i < view->count; i++) {
        SdkNode child = sdk_child(node, i);
        const SplitBox *box = &view->boxes[i];
        bool drawn = (box->flags & split_box_drawn) != 0;
        uint32_t box_left = split_box_left(box);
        uint32_t box_right = split_box_right(box);
        if (drawn) {
            paint_piece(child, view, box);
        }
        uint32_t left = drawn ? box_left : 0;
        uint32_t width = drawn ? box_right - box_left : view->width;
        sdk_place(child, sdk_point(sdk_left(view->origin) + left, sdk_top(view->origin)), sdk_size(width, view->height));
        sdk_a11y(child, sdk_role_image, work_split_part_text);
    }
}

SdkSize work_split_bar_measure(SdkNode node, SdkSize max) {
    (void)node;
    uint32_t limit = sdk_width(max);
    uint32_t width = limit == sdk_pack_mask ? default_width : larger(limit, min_width);
    return sdk_size(width, split_height());
}

void work_split_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t width = sdk_width(size);
    uint32_t height = sdk_height(size);
    SplitPiece pieces[split_lay_max_pieces];
    SplitPaint view;
    view.boxes = split_boxes;
    view.origin = point;
    view.width = width;
    view.height = height;
    view.border = larger(sdk_token(sdk_token_border_width), min_border);
    view.count = read_children(node, pieces, &view.any_known);
    split_lay(pieces, view.count, width, view.boxes);
    expose_bar(node, view.any_known);
    if (!view.any_known) {
        paint_unknown(&view);
    }
    finish_children(node, &view);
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
