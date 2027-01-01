#ifndef JUI_TEXT_LAYOUT_INTERNAL_H
#define JUI_TEXT_LAYOUT_INTERNAL_H

#include "text/layout/layout.h"

enum { walk_soft_hyphen = 0xAD, walk_sign = 0xFFFFFF };

struct text_walk {
    const struct text_style *style;
    struct text_span span;
    uint32_t next;
    uint32_t start;
    uint32_t codepoint;
    uint32_t previous;
    uint32_t face;
    uint32_t glyph;
    int32_t pen;
    int32_t advance;
    bool started;
    bool replaced;
    bool unknown;
};

static inline void walk_open(struct text_walk *walk, const struct text_style *style, struct text_span span) {
    *walk = (struct text_walk){.style = style, .span = span};
}

__attribute__((warn_unused_result)) bool walk_next(struct text_walk *walk);
__attribute__((warn_unused_result)) int32_t walk_scale(int32_t units, int32_t size, int32_t per_em);
__attribute__((warn_unused_result)) int32_t walk_sign_side(int32_t size);
__attribute__((warn_unused_result)) int32_t walk_size(const struct text_style *style);

#endif
