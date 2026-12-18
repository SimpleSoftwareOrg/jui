#include "icons/icons.h"
#include "render/paint/src/internal.h"

enum { half = 2 };

struct render_area paint_area(const JuiRect *rect, int32_t scale) {
    struct render_area area = {paint_scaled(sdk_left(rect->point), scale), paint_scaled(sdk_top(rect->point), scale),
                               paint_scaled(sdk_width(rect->size), scale), paint_scaled(sdk_height(rect->size), scale)};
    return area;
}

static void clip_to(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    if (draw->clip == 0 || draw->clip > frame->clip_count || draw->clip > jui_clip_cap) {
        render_list_clip(target->canvas.list, NULL);
        return;
    }
    struct render_area area = paint_clip_of(target, frame, draw);
    render_list_clip(target->canvas.list, &area);
}

static void paint_rect(struct paint_target *target, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    struct render_box_style style = paint_box_style(draw->style, target->scale);
    render_list_box(target->canvas.list, &area, &style);
}

static uint32_t paint_icon(struct paint_target *target, const JuiDraw *draw) {
    if (target->fonts.icons == NULL) {
        return 0;
    }
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    int32_t side = area.width < area.height ? area.width : area.height;
    uint32_t style = draw->style & sdk_pack_mask;
    struct icons_mark mark = {draw->style >> sdk_pack_shift, area.left + (area.width - side) / half, area.top + (area.height - side) / half, side,
                              paint_colour(paint_styles[style < sdk_style_count ? style : sdk_style_body].colour)};
    return icons_draw(&target->canvas, target->fonts.icons, mark);
}

static uint32_t paint_draw(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    clip_to(target, frame, draw);
    if (draw->kind == jui_draw_rect) {
        paint_rect(target, draw);
        return 0;
    }
    if (draw->kind == jui_draw_icon) {
        return paint_icon(target, draw);
    }
    return draw->kind == jui_draw_text ? paint_text(target, frame, draw) : 0;
}

uint32_t paint_frame(struct paint_target *target, const JuiFrame *frame) {
    uint32_t missing = 0;
    for (uint32_t index = 0; index < frame->draw_count && index < jui_draw_cap; index++) {
        missing += paint_draw(target, frame, &frame->draws[index]);
    }
    render_list_clip(target->canvas.list, NULL);
    return missing;
}
