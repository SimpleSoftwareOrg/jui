#ifndef JUI_TEXT_GLYPH_H
#define JUI_TEXT_GLYPH_H

#include <stdbool.h>
#include <stdint.h>

#include "text/font/font.h"
#include "text/msdf/msdf.h"

struct glyph_box {
    double plane_left;
    double plane_bottom;
    double plane_right;
    double plane_top;
    int32_t width;
    int32_t height;
    int32_t advance;
    bool inked;
};

struct glyph_job {
    struct font_outline outline;
    struct msdf_shape shape;
    struct msdf_tile tile;
    struct glyph_box box;
    struct msdf_point translation;
    const struct font_face *face;
    double glyph_pixels;
    double range;
    double units_per_em;
};

void glyph_open(struct glyph_job *job, const struct font_face *face, double glyph_pixels, double range);
__attribute__((warn_unused_result)) bool glyph_measure(struct glyph_job *job, uint32_t glyph);
__attribute__((warn_unused_result)) bool glyph_render(struct glyph_job *job, uint8_t *pixels, int32_t stride);

#endif
