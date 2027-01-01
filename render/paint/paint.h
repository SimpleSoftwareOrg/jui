#ifndef JUI_RENDER_PAINT_H
#define JUI_RENDER_PAINT_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/scroll.h"
#include "render/render.h"
#include "text/layout/layout.h"

enum paint_limits { paint_scale_unit = 120, paint_scale_limit = 480 };

struct paint_fonts {
    const struct text_font *regular;
    const struct text_font *strong;
    const struct text_font *icons;
    const struct text_font *code;
};

struct paint_image {
    uint32_t draw;
    uint32_t picture;
};

struct paint_images {
    const struct paint_image *entries;
    uint32_t count;
};

struct paint_target {
    struct text_canvas canvas;
    struct paint_fonts fonts;
    int32_t scale;
    struct paint_images images;
};

enum { paint_bar_alpha = 0x66, paint_bar_touch = 1 << 15, paint_bar_wide_shift = 16 };

struct paint_scroll {
    JuiRect viewport;
    uint32_t content;
    uint32_t offset;
    uint32_t axis;
    uint32_t variants;
    uint32_t shown;
    JuiShift shift;
};

struct paint_words {
    uint8_t colour;
    uint8_t size;
    uint8_t line;
    bool strong;
    bool code;
};

_Static_assert(jui_shift_fine == paint_scale_unit, "a shift is told in parts that every scale holds whole");

__attribute__((warn_unused_result)) static inline uint32_t paint_unit(int32_t scale) {
    return (uint32_t)scale * render_subpixels;
}

__attribute__((warn_unused_result)) struct render_colour paint_colour(uint32_t token);
__attribute__((warn_unused_result)) const struct paint_words *paint_words_of(uint32_t style);
__attribute__((warn_unused_result)) const struct text_font *paint_font_of(const struct paint_fonts *fonts, uint32_t style);
__attribute__((warn_unused_result)) struct render_box_style paint_box_style(uint32_t box, int32_t scale);
__attribute__((warn_unused_result)) struct render_area paint_area(const JuiRect *rect, int32_t scale);
__attribute__((warn_unused_result)) bool paint_in_view(const JuiFrame *frame, const JuiDraw *draw, const struct render_surface *surface,
                                                       int32_t scale);
__attribute__((warn_unused_result)) uint32_t paint_frame(struct paint_target *target, const JuiFrame *frame);
void paint_clip_around(struct paint_target *target, const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool paint_scrollbar(struct paint_target *target, const struct paint_scroll *scroll);

#endif
