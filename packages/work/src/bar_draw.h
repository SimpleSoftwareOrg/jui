#ifndef JUI_PACKAGES_WORK_SRC_BAR_DRAW_H
#define JUI_PACKAGES_WORK_SRC_BAR_DRAW_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"

enum {
    bar_round_left = 1,
    bar_round_right = 2,
    bar_halves = 2,
    bar_box_corners = 4,
    bar_pair_count = 2,
    bar_pill_points = 14,
    bar_partial_points = 9,
    bar_sine_scale = 222,
    bar_circle_scale = 256,
    bar_ascii_max = 127,
    bar_rect_left = 0,
    bar_rect_top = 1,
    bar_rect_right = 2,
    bar_rect_bottom = 3
};

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
} BarBox;

typedef struct {
    uint32_t left;
    uint32_t right;
    uint32_t middle;
    uint32_t radius;
} BarPill;

__attribute__((warn_unused_result)) uint32_t bar_tone_colour(uint32_t tone);
void bar_pill_fill(const BarPill *pill, uint32_t colour);
void bar_put_unknown(void);
void bar_piece_fill(const BarBox *box, uint32_t flags, uint32_t colour);
void bar_piece_frame(const BarBox *box, uint32_t flags, uint32_t border, uint32_t colour);

__attribute__((warn_unused_result)) bool bar_number_known(SdkNode node, uint32_t slot);
void bar_fill_box(const uint32_t *box, uint32_t colour);
void bar_rounded_fill(const uint32_t *bar, uint32_t width, uint32_t colour);
void bar_dash(const uint32_t *bar, uint32_t overhang);

#endif
