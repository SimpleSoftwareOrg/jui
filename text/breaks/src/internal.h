#ifndef JUI_TEXT_BREAKS_INTERNAL_H
#define JUI_TEXT_BREAKS_INTERNAL_H

#include "text/breaks/breaks.h"

enum breaks_line_class {
    breaks_line_al,
    breaks_line_bk,
    breaks_line_cr,
    breaks_line_lf,
    breaks_line_nl,
    breaks_line_sp,
    breaks_line_zw,
    breaks_line_zwj,
    breaks_line_cm,
    breaks_line_wj,
    breaks_line_gl,
    breaks_line_op,
    breaks_line_cl,
    breaks_line_cp,
    breaks_line_qu,
    breaks_line_ex,
    breaks_line_is,
    breaks_line_sy,
    breaks_line_nu,
    breaks_line_pr,
    breaks_line_po,
    breaks_line_ba,
    breaks_line_bb,
    breaks_line_hy,
    breaks_line_in,
    breaks_line_b2,
    breaks_line_ns,
    breaks_line_count
};

enum breaks_cluster_class { breaks_cluster_other, breaks_cluster_cr, breaks_cluster_lf, breaks_cluster_control, breaks_cluster_extend };

enum breaks_pair_action { breaks_prohibited = 0, breaks_indirect = 1, breaks_direct = 2 };

enum {
    breaks_point_mask = 0x1FFFFFu,
    breaks_line_shift = 21,
    breaks_line_mask = 0x1Fu,
    breaks_cluster_shift = 26,
    breaks_pair_bits = 2,
    breaks_pair_mask = 3
};

extern const uint32_t breaks_ranges[];
extern const uint32_t breaks_range_count;
extern const uint64_t breaks_pairs[breaks_line_count];

__attribute__((warn_unused_result)) uint32_t breaks_range_of(uint32_t codepoint);

#endif
