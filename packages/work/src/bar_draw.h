#ifndef JUI_PACKAGES_WORK_SRC_BAR_DRAW_H
#define JUI_PACKAGES_WORK_SRC_BAR_DRAW_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"

enum {
    bar_round_left = 1,
    bar_round_right = 2
};

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
} BarBox;

uint32_t bar_tone_colour(uint32_t tone);
bool bar_number_known(SdkNode node, uint32_t slot);
void bar_put_unknown(void);
void bar_fill_box(const uint32_t *box, uint32_t colour);
void bar_rounded_fill(const uint32_t *bar, uint32_t width, uint32_t colour);
void bar_dash(const uint32_t *bar, uint32_t overhang);
void bar_piece_fill(const BarBox *box, uint32_t flags, uint32_t colour);
void bar_piece_frame(const BarBox *box, uint32_t flags, uint32_t border, uint32_t colour);

#endif
