#ifndef JUI_TEXT_FONT_H
#define JUI_TEXT_FONT_H

#include <stdbool.h>
#include <stdint.h>

enum font_limits { font_point_capacity = 160, font_contour_capacity = 64, font_component_depth = 8 };

struct font_face {
    const uint8_t *bytes;
    uint32_t size;
    uint32_t character_map;
    uint32_t glyph_data;
    uint32_t glyph_locations;
    uint32_t horizontal_metrics;
    uint32_t positioning;
    uint32_t units_per_em;
    uint32_t glyph_count;
    uint32_t metric_count;
    int32_t ascender;
    int32_t descender;
    int32_t line_gap;
    bool long_locations;
};

struct font_outline {
    int32_t columns[font_point_capacity];
    int32_t rows[font_point_capacity];
    bool on_curve[font_point_capacity];
    uint32_t flags[font_point_capacity];
    uint32_t ends[font_contour_capacity];
    uint32_t point_count;
    uint32_t contour_count;
};

__attribute__((warn_unused_result)) bool font_open(struct font_face *face, const uint8_t *bytes, uint32_t size);
__attribute__((warn_unused_result)) uint32_t font_glyph(const struct font_face *face, uint32_t codepoint);
__attribute__((warn_unused_result)) int32_t font_advance(const struct font_face *face, uint32_t glyph);
__attribute__((warn_unused_result)) int32_t font_kerning(const struct font_face *face, uint32_t left, uint32_t right);
__attribute__((warn_unused_result)) bool font_read_outline(const struct font_face *face, uint32_t glyph, struct font_outline *outline);
__attribute__((warn_unused_result)) uint32_t font_read16(const struct font_face *face, uint32_t offset);
__attribute__((warn_unused_result)) uint32_t font_read32(const struct font_face *face, uint32_t offset);
__attribute__((warn_unused_result)) int32_t font_signed16(const struct font_face *face, uint32_t offset);

#endif
