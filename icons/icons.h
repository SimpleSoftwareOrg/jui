#ifndef JUI_ICONS_ICONS_H
#define JUI_ICONS_ICONS_H

#include <stdint.h>

#include "render/render.h"
#include "text/layout/layout.h"

enum icons_limits { icons_count = 63, icons_first_codepoint = 0xE000, icons_fallback = 19 };

struct icons_mark {
    uint32_t icon;
    int32_t left;
    int32_t top;
    int32_t size;
    struct render_colour colour;
};

__attribute__((warn_unused_result)) uint32_t icons_find(struct text_span name);
__attribute__((warn_unused_result)) uint32_t icons_codepoint(uint32_t icon);
__attribute__((warn_unused_result)) uint32_t icons_draw(struct text_canvas *canvas, const struct text_font *font, struct icons_mark mark);

#endif
