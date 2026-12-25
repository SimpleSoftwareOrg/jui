#include "internal.h"

#include "text/breaks/breaks.h"

static const struct font_face *first_face(const struct text_style *style) {
    return style->font->count == 0 ? NULL : style->font->faces[0];
}

int32_t text_ascent(const struct text_style *style) {
    const struct font_face *face = first_face(style);
    return face == NULL ? 0 : walk_scale(face->ascender, walk_size(style), (int32_t)face->units_per_em);
}

int32_t text_line_height(const struct text_style *style) {
    const struct font_face *face = first_face(style);
    if (face == NULL) {
        return 0;
    }
    return walk_scale(face->ascender - face->descender + face->line_gap, walk_size(style), (int32_t)face->units_per_em);
}

int32_t text_width_raw(const struct text_style *style, const uint8_t *bytes, uint32_t length) {
    struct text_span span = {bytes, length};
    struct text_walk walk;
    walk_open(&walk, style, span);
    while (walk_next(&walk)) {
    }
    return walk.pen + walk.advance;
}

int32_t text_caret_raw(const struct text_style *style, const uint8_t *bytes, uint32_t length, uint32_t index) {
    struct text_span span = {bytes, length};
    struct text_walk walk;
    walk_open(&walk, style, span);
    while (walk_next(&walk)) {
        if (walk.start >= index) {
            return walk.pen;
        }
    }
    return walk.pen + walk.advance;
}

static int32_t distance(int32_t first, int32_t second) {
    return first > second ? first - second : second - first;
}

uint32_t text_hit_raw(const struct text_style *style, const uint8_t *bytes, uint32_t length, int32_t offset) {
    struct text_span span = {bytes, length};
    struct text_walk walk;
    walk_open(&walk, style, span);
    uint32_t best = 0;
    int32_t best_distance = distance(0, offset);
    while (walk_next(&walk)) {
        if (walk.start > 0 && breaks_cluster_boundary(walk.previous, walk.codepoint) && distance(walk.pen, offset) < best_distance) {
            best = walk.start;
            best_distance = distance(walk.pen, offset);
        }
        if (walk.pen - offset > best_distance) {
            return best;
        }
    }
    return distance(walk.pen + walk.advance, offset) < best_distance ? length : best;
}
