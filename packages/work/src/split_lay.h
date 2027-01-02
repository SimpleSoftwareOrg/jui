#ifndef JUI_PACKAGES_WORK_SRC_SPLIT_LAY_H
#define JUI_PACKAGES_WORK_SRC_SPLIT_LAY_H

#include <stdbool.h>
#include <stdint.h>

enum {
    split_lay_max_pieces = 8,
    split_lay_scale = 1000,
    split_lay_gap = 3,
    split_lay_min_width = 4,
    split_box_drawn = 1,
    split_box_round_left = 2,
    split_box_round_right = 4,
    split_box_shift = 16
};

typedef struct {
    int32_t length;
    int32_t start;
    bool known;
    bool has_start;
} SplitPiece;

typedef struct {
    uint32_t span;
    uint32_t flags;
} SplitBox;

__attribute__((warn_unused_result)) static inline uint32_t split_box_left(const SplitBox *box) {
    return box->span & UINT16_MAX;
}

__attribute__((warn_unused_result)) static inline uint32_t split_box_right(const SplitBox *box) {
    return box->span >> split_box_shift;
}

void split_lay(const SplitPiece *pieces, uint32_t count, uint32_t width, SplitBox *boxes);

#endif
