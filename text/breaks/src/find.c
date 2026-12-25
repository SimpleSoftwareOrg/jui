#include "internal.h"

enum { halves = 2 };

static const uint32_t outside = ((uint32_t)breaks_line_al << breaks_line_shift) | ((uint32_t)breaks_cluster_other << breaks_cluster_shift);

uint32_t breaks_range_of(uint32_t codepoint) {
    uint32_t low = 0;
    uint32_t high = breaks_range_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / halves;
        if ((breaks_ranges[middle] & breaks_point_mask) <= codepoint) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low == 0 ? outside : breaks_ranges[low - 1];
}
