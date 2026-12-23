#ifndef JUI_TEXT_ATLAS_TESTS_RECT_FONT_H
#define JUI_TEXT_ATLAS_TESTS_RECT_FONT_H

#include <stdbool.h>
#include <stdint.h>

#include "text/atlas/atlas.h"

enum {
    rect_font_buffer_bytes = 2048,
    font_units_per_em = 1000,
};

struct glyph_spec {
    int32_t width;
    int32_t height;
};

bool rect_font_open(struct font_face *face, uint8_t *bytes, const struct glyph_spec *specs, uint32_t count);

#endif
