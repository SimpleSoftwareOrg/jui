#ifndef JUI_TEXT_EDIT_H
#define JUI_TEXT_EDIT_H

#include <stdint.h>

#include "render/render.h"
#include "text/layout/layout.h"

struct text_block {
    const struct text_style *style;
    struct text_span span;
    const struct text_lines *lines;
    int32_t left;
    int32_t top;
    int32_t line_height;
};

struct text_range {
    uint32_t start;
    uint32_t end;
};

struct text_areas {
    struct render_area *items;
    uint32_t capacity;
    uint32_t count;
};

__attribute__((warn_unused_result)) uint32_t text_edit_line_of(const struct text_block *block, uint32_t index);
__attribute__((warn_unused_result)) int32_t text_edit_baseline(const struct text_block *block, uint32_t line);
__attribute__((warn_unused_result)) struct render_area text_edit_caret(const struct text_block *block, uint32_t index, int32_t width);
__attribute__((warn_unused_result)) uint32_t text_edit_hit(const struct text_block *block, int32_t across, int32_t down);
void text_edit_selection(const struct text_block *block, struct text_range range, struct text_areas *areas);
void text_edit_underline(const struct text_block *block, struct text_range range, struct text_areas *areas);

__attribute__((warn_unused_result)) uint32_t text_edit_next_cluster_raw(const uint8_t *bytes, uint32_t length, uint32_t index);
__attribute__((warn_unused_result)) uint32_t text_edit_previous_cluster_raw(const uint8_t *bytes, uint32_t length, uint32_t index);
__attribute__((warn_unused_result)) uint32_t text_edit_next_word_raw(const uint8_t *bytes, uint32_t length, uint32_t index);
__attribute__((warn_unused_result)) uint32_t text_edit_previous_word_raw(const uint8_t *bytes, uint32_t length, uint32_t index);
__attribute__((warn_unused_result)) struct text_range text_edit_word_at_raw(const uint8_t *bytes, uint32_t length, uint32_t index);
__attribute__((warn_unused_result)) uint32_t text_edit_line_start(const struct text_block *block, uint32_t index);
__attribute__((warn_unused_result)) uint32_t text_edit_line_end(const struct text_block *block, uint32_t index);
__attribute__((warn_unused_result)) uint32_t text_edit_vertical(const struct text_block *block, uint32_t index, int32_t across,
                                                                int32_t step);

__attribute__((warn_unused_result)) static inline uint32_t text_edit_next_cluster(struct text_span span, uint32_t index) {
    return text_edit_next_cluster_raw(span.bytes, span.length, index);
}

__attribute__((warn_unused_result)) static inline uint32_t text_edit_previous_cluster(struct text_span span, uint32_t index) {
    return text_edit_previous_cluster_raw(span.bytes, span.length, index);
}

__attribute__((warn_unused_result)) static inline uint32_t text_edit_next_word(struct text_span span, uint32_t index) {
    return text_edit_next_word_raw(span.bytes, span.length, index);
}

__attribute__((warn_unused_result)) static inline uint32_t text_edit_previous_word(struct text_span span, uint32_t index) {
    return text_edit_previous_word_raw(span.bytes, span.length, index);
}

__attribute__((warn_unused_result)) static inline struct text_range text_edit_word_at(struct text_span span, uint32_t index) {
    return text_edit_word_at_raw(span.bytes, span.length, index);
}

#endif
