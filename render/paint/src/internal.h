#ifndef JUI_RENDER_PAINT_INTERNAL_H
#define JUI_RENDER_PAINT_INTERNAL_H

#include "render/paint/paint.h"

enum { paint_none = sdk_token_count, paint_keep = sdk_token_count + 1, paint_black = sdk_token_count + 2 };
enum { paint_look_ring = sdk_box_count, paint_look_count = sdk_box_count + 1 };

struct paint_look {
    uint8_t fill;
    uint8_t border;
    uint8_t hover_fill;
    uint8_t hover_border;
    uint8_t pressed_fill;
    uint8_t pressed_border;
    uint8_t focus_border;
    uint8_t width;
    uint8_t radius;
};

extern const struct paint_look paint_looks[paint_look_count];
extern const struct paint_words paint_styles[sdk_style_count];

__attribute__((warn_unused_result)) int32_t paint_scaled(uint32_t pixels, int32_t scale);
__attribute__((warn_unused_result)) bool paint_outline(uint32_t box, int32_t scale, struct render_area *area,
                                                       struct render_box_style *style);
void paint_lift(struct render_list *list, uint32_t box, int32_t scale, const struct render_area *area);
void paint_faint(uint32_t share);
__attribute__((warn_unused_result)) struct render_colour paint_rgba(uint32_t value);
__attribute__((warn_unused_result)) struct render_colour paint_ink(uint32_t style);
void paint_check_mark(struct paint_target *target, uint32_t box, const struct render_area *area, struct render_colour rim);
void paint_shape(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw);
void paint_picture(struct paint_target *target, const JuiDraw *draw, uint32_t index);
void paint_scrim(struct paint_target *target);
__attribute__((warn_unused_result)) struct render_area paint_moved(struct render_area area, JuiShift shift);
__attribute__((warn_unused_result)) struct render_area paint_clip_of(const struct paint_target *target, const JuiFrame *frame,
                                                                     const JuiDraw *draw);
__attribute__((warn_unused_result)) uint32_t paint_text(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw);

#endif
