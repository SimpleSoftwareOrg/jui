#ifndef JUI_TEXT_LAYOUT_H
#define JUI_TEXT_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>

#include "render/render.h"
#include "text/atlas/atlas.h"
#include "text/font/font.h"

enum text_limits { text_unknown_kept = 4, text_font_whole = 3, text_face_capacity = 6, text_size_limit = 16383, text_replacement = 0xFFFD };

struct text_font {
    const struct font_face *faces[text_face_capacity];
    uint32_t atlas_faces[text_face_capacity];
    uint32_t count;
};

struct text_style {
    const struct text_font *font;
    int32_t size;
    struct render_colour colour;
};

struct text_span {
    const uint8_t *bytes;
    uint32_t length;
};

static const struct text_span text_hyphen = {(const uint8_t *)"-", 1};

struct text_line {
    uint32_t start;
    uint32_t end;
    int32_t width;
};

struct text_lines {
    struct text_line *items;
    uint32_t capacity;
    uint32_t count;
};

struct text_pen {
    int32_t left;
    int32_t baseline;
};

struct text_unknown {
    uint32_t count;
    uint32_t owner;
    uint32_t signs[text_unknown_kept];
};

struct text_canvas {
    struct render_list *list;
    struct text_atlas *atlas;
    struct text_unknown *unknown;
    uint32_t owner;
};

__attribute__((warn_unused_result)) uint32_t text_decode_raw(const uint8_t *bytes, uint32_t length, uint32_t *offset);
__attribute__((warn_unused_result)) int32_t text_ascent(const struct text_style *style);
__attribute__((warn_unused_result)) int32_t text_line_height(const struct text_style *style);
__attribute__((warn_unused_result)) int32_t text_width_raw(const struct text_style *style, const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) int32_t text_caret_raw(const struct text_style *style, const uint8_t *bytes, uint32_t length,
                                                           uint32_t index);
__attribute__((warn_unused_result)) uint32_t text_hit_raw(const struct text_style *style, const uint8_t *bytes, uint32_t length,
                                                          int32_t offset);
__attribute__((warn_unused_result)) bool text_breaks_softly_raw(const uint8_t *bytes, uint32_t length, uint32_t end);
__attribute__((warn_unused_result)) struct text_line text_next_line(const struct text_style *style, struct text_span span, uint32_t start,
                                                                    int32_t width);
__attribute__((warn_unused_result)) bool text_wrap(const struct text_style *style, struct text_span span, int32_t width,
                                                   struct text_lines *lines);
__attribute__((warn_unused_result)) uint32_t text_draw(struct text_canvas *canvas, const struct text_style *style, struct text_span span,
                                                       struct text_pen pen);

__attribute__((warn_unused_result)) static inline uint32_t text_decode(struct text_span span, uint32_t *offset) {
    return text_decode_raw(span.bytes, span.length, offset);
}

__attribute__((warn_unused_result)) static inline int32_t text_width(const struct text_style *style, struct text_span span) {
    return text_width_raw(style, span.bytes, span.length);
}

__attribute__((warn_unused_result)) static inline int32_t text_caret(const struct text_style *style, struct text_span span,
                                                                     uint32_t index) {
    return text_caret_raw(style, span.bytes, span.length, index);
}

__attribute__((warn_unused_result)) static inline uint32_t text_hit(const struct text_style *style, struct text_span span, int32_t offset) {
    return text_hit_raw(style, span.bytes, span.length, offset);
}

__attribute__((warn_unused_result)) static inline bool text_breaks_softly(struct text_span span, uint32_t end) {
    return text_breaks_softly_raw(span.bytes, span.length, end);
}

#endif
