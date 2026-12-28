#ifndef JUI_PACKAGES_WORK_SRC_SPLIT_LAY_H
#define JUI_PACKAGES_WORK_SRC_SPLIT_LAY_H

#include <stdbool.h>
#include <stdint.h>

enum {
    split_lay_max_pieces = 8,
    split_lay_scale = 1000,
    split_lay_gap = 3,
    split_lay_min_width = 4
};

typedef struct {
    int32_t length;
    int32_t start;
    bool known;
    bool has_start;
} SplitPiece;

typedef struct {
    uint32_t left;
    uint32_t right;
    bool drawn;
    bool round_left;
    bool round_right;
} SplitBox;

void split_lay(const SplitPiece *pieces, uint32_t count, uint32_t width, SplitBox *boxes);

#endif
