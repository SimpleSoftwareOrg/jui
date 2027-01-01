#include "render/paint/src/internal.h"

enum shape_constants {
    quarter_subpixels = render_subpixels / sdk_path_unit,
    turn_ratio = render_turn / sdk_turn_whole,
    alpha_mask = 255,
    colour_shift = 8,
    style_largest = 2,
    block_points = 2
};

static struct render_packing packing_of(int32_t scale) {
    int32_t bounded = scale < 0 ? 0 : (scale > paint_scale_limit ? paint_scale_limit : scale);
    struct render_packing packing = {bounded * quarter_subpixels, paint_scale_unit};
    return packing;
}

static int32_t quarters(uint32_t value, struct render_packing packing) {
    return (int32_t)(value & render_packed_mask) * packing.multiplier / packing.divisor;
}

static struct render_path path_of(const struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw, bool closed) {
    uint32_t first = draw->text_offset < jui_point_cap ? draw->text_offset : 0;
    uint32_t count = draw->text_length <= jui_point_cap - first && first + draw->text_length <= frame->point_count ? draw->text_length : 0;
    struct render_path path = {NULL, count, closed, &frame->points[first], packing_of(target->scale)};
    return path;
}

static uint32_t chosen(uint32_t pen, uint32_t shift) {
    uint32_t value = pen >> shift & sdk_pen_style_mask;
    return value > style_largest ? 0 : value;
}

static void paint_stroke(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    uint32_t pen = draw->size;
    struct render_path path = path_of(target, frame, draw, (pen & sdk_pen_closed) != 0);
    struct render_stroke_style style = {quarters(pen & sdk_pen_width_mask, path.packing),
                                        paint_scaled(pen >> sdk_pen_dash_shift & sdk_pen_length_mask, target->scale),
                                        paint_scaled(pen >> sdk_pen_gap_shift & sdk_pen_length_mask, target->scale),
                                        0,
                                        chosen(pen, sdk_pen_cap_shift),
                                        chosen(pen, sdk_pen_join_shift),
                                        paint_rgba(draw->style)};
    (void)render_list_stroke(target->canvas.list, &path, &style);
}

static int32_t highest(const struct render_path *path) {
    int32_t top = path->count > 0 ? render_path_point(path, 0).top : 0;
    for (uint32_t index = 1; index < path->count; index++) {
        int32_t down = render_path_point(path, index).top;
        top = down < top ? down : top;
    }
    return top;
}

static void paint_area_shape(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    struct render_path path = path_of(target, frame, draw, false);
    int32_t baseline = quarters(draw->size, path.packing);
    struct render_paint paint = render_paint_solid(paint_rgba(draw->style));
    paint.toward = paint_rgba(draw->style >> colour_shift << colour_shift | (draw->size >> sdk_area_fade_shift & alpha_mask));
    paint.start.top = highest(&path);
    paint.end.top = baseline;
    (void)render_list_area(target->canvas.list, &path, baseline, &paint);
}

static int32_t smaller(int32_t first, int32_t second) {
    return first < second ? first : second;
}

static int32_t distance(int32_t first, int32_t second) {
    return first < second ? second - first : first - second;
}

static void paint_block(struct paint_target *target, const struct render_path *path, struct render_colour colour) {
    struct render_point corner = render_path_point(path, 0);
    struct render_point far = render_path_point(path, 1);
    struct render_area area = {smaller(corner.left, far.left), smaller(corner.top, far.top), distance(corner.left, far.left), distance(corner.top, far.top)};
    struct render_box_style style = {{0, 0, 0, 0}, 0, colour, colour};
    (void)render_list_box(target->canvas.list, &area, &style);
}

static void paint_fill_shape(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    struct render_path path = path_of(target, frame, draw, true);
    if (path.count == block_points) {
        paint_block(target, &path, paint_rgba(draw->style));
        return;
    }
    struct render_paint paint = render_paint_solid(paint_rgba(draw->style));
    (void)render_list_fill(target->canvas.list, &path, &paint);
}

static void paint_arc(struct paint_target *target, const JuiDraw *draw) {
    struct render_packing packing = packing_of(target->scale);
    struct render_point centre = {quarters(draw->point >> sdk_pack_shift, packing), quarters(draw->point, packing)};
    uint32_t turns = draw->text_offset;
    struct render_arc_style style = {centre,
                                     quarters(draw->size >> sdk_pack_shift, packing),
                                     quarters(draw->size, packing),
                                     (int32_t)(turns >> sdk_pack_shift) * turn_ratio,
                                     (int32_t)(turns & sdk_pack_mask) * turn_ratio,
                                     paint_rgba(draw->style)};
    (void)render_list_arc(target->canvas.list, &style);
}

void paint_shape(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    if (draw->kind == jui_draw_stroke) {
        paint_stroke(target, frame, draw);
    }
    if (draw->kind == jui_draw_fill) {
        paint_fill_shape(target, frame, draw);
    }
    if (draw->kind == jui_draw_area) {
        paint_area_shape(target, frame, draw);
    }
    if (draw->kind == jui_draw_arc) {
        paint_arc(target, draw);
    }
}
