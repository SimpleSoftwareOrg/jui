#include "core/frame/motion.h"
#include "icons/icons.h"
#include "render/paint/src/internal.h"

enum {
    half = 2,
    wave_spread = 6,
    wave_alpha = 51,
    ripple_alpha = 26,
    ripple_borderless_alpha = 24,
    ripple_primary_alpha = 14,
    ripple_start_share = 5
};

struct render_area paint_area(const JuiRect *rect, int32_t scale) {
    struct render_area area = {paint_scaled(sdk_left(rect->point), scale), paint_scaled(sdk_top(rect->point), scale),
                               paint_scaled(sdk_width(rect->size), scale), paint_scaled(sdk_height(rect->size), scale)};
    return area;
}

static bool clipped(const JuiFrame *frame, const JuiDraw *draw) {
    return draw->clip != 0 && draw->clip <= frame->clip_count && draw->clip <= jui_clip_cap && (draw->clip & jui_clip_layer) == 0;
}

static struct render_area shifted(const JuiFrame *frame, const JuiDraw *draw, struct render_area area, int32_t scale) {
    bool known = draw->node < frame->nodes && draw->node < jui_frame_node_cap;
    return paint_moved(area, known ? jui_frame_content_shift(frame, draw->node) : (JuiShift){0, 0}, scale);
}

bool paint_in_view(const JuiFrame *frame, const JuiDraw *draw, const struct render_surface *surface, int32_t scale) {
    const struct paint_target target = {.scale = scale};
    JuiRect rect = {draw->point, draw->size};
    struct render_area window = {0, 0, (int32_t)(surface->width * render_subpixels), (int32_t)(surface->height * render_subpixels)};
    struct render_area area = shifted(frame, draw, paint_area(&rect, scale), scale);
    struct render_area seen = render_area_meet(&area, &window);
    if (clipped(frame, draw)) {
        struct render_area clip = paint_clip_of(&target, frame, draw);
        seen = render_area_meet(&seen, &clip);
    }
    return seen.width > 0 && seen.height > 0;
}

static void clip_to(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    if (!clipped(frame, draw)) {
        render_list_clip(target->canvas.list, NULL);
        return;
    }
    struct render_area area = paint_clip_of(target, frame, draw);
    render_list_clip(target->canvas.list, &area);
}

void paint_clip_around(struct paint_target *target, const JuiFrame *frame, uint32_t node) {
    const JuiDraw own = {.clip = frame->clip[node], .node = node};
    clip_to(target, frame, &own);
}

static uint8_t blended(uint8_t before, uint8_t after, uint32_t share) {
    return (before * (jui_motion_full - share) + after * share) / jui_motion_full & UINT8_MAX;
}

static struct render_colour mixed(struct render_colour before, struct render_colour after, uint32_t share) {
    struct render_colour one = before.alpha == 0 ? after : before;
    struct render_colour other = after.alpha == 0 ? before : after;
    return (struct render_colour){blended(one.red, other.red, share), blended(one.green, other.green, share), blended(one.blue, other.blue, share),
                                  blended(before.alpha, after.alpha, share)};
}

static int32_t clamped_axis(int32_t value, int32_t low, int32_t span) {
    int32_t high = low + span;
    return value < low ? low : (value > high ? high : value);
}

static struct render_colour scaled_colour(uint32_t token, uint32_t base, uint32_t share) {
    struct render_colour colour = paint_colour(token);
    uint32_t alpha = base * share / jui_motion_full;
    colour.alpha = (uint8_t)(colour.alpha * alpha / UINT8_MAX);
    return colour;
}

static int32_t ripple_axis(int32_t origin, int32_t span, uint32_t point, int32_t scale) {
    return point == UINT32_MAX ? origin + span / half : clamped_axis(origin + paint_scaled(point, scale), origin, span);
}

static uint32_t ripple_token(uint32_t box, uint32_t *base) {
    uint32_t kind = box & UINT8_MAX;
    bool error = (box & (uint32_t)sdk_variant_error << sdk_variant_shift) != 0;
    bool primary = kind == sdk_box_button_primary || kind == sdk_box_check_mark || kind == sdk_box_check_mixed;
    bool borderless = kind == sdk_box_button_borderless;
    *base = primary ? ripple_primary_alpha : (borderless ? ripple_borderless_alpha : ripple_alpha);
    if (primary) {
        return error ? sdk_token_color_text_on_error : sdk_token_color_text_inverse;
    }
    return error ? sdk_token_color_error : (borderless ? sdk_token_color_text_button : sdk_token_color_text);
}

static float ripple_radius(const struct render_area *area, struct render_point centre, uint32_t progress) {
    int32_t far_across = centre.left - area->left > area->left + area->width - centre.left ? centre.left - area->left : area->left + area->width - centre.left;
    int32_t far_down = centre.top - area->top > area->top + area->height - centre.top ? centre.top - area->top : area->top + area->height - centre.top;
    float reach = __builtin_sqrtf((float)far_across * (float)far_across + (float)far_down * (float)far_down);
    float start = reach / (float)ripple_start_share;
    float radius = (start + (reach - start) * (float)progress / (float)jui_motion_full) / (float)render_subpixels;
    return radius > 1.0f ? radius : 1.0f;
}

struct effect_box {
    struct render_area area;
    struct render_box_style style;
    uint32_t box;
};

static uint32_t effect_colour_token(const JuiWayEffect *effect, uint32_t box, uint32_t *base) {
    if (effect->kind == jui_way_effect_ripple) {
        return ripple_token(box, base);
    }
    *base = wave_alpha;
    return (box & (uint32_t)sdk_variant_error << sdk_variant_shift) != 0 ? sdk_token_color_error : sdk_token_color_primary;
}

static void paint_effect(struct paint_target *target, const JuiWayEffect *effect, const struct effect_box *box) {
    uint32_t base = wave_alpha;
    struct render_colour colour = scaled_colour(effect_colour_token(effect, box->box, &base), base, effect->alpha);
    bool ripple = effect->kind == jui_way_effect_ripple;
    int32_t grow = ripple ? 0 : paint_scaled(wave_spread, target->scale) * (int32_t)effect->progress / jui_motion_full;
    int32_t corner = box->style.radii[0] + grow;
    struct render_area area = {box->area.left - grow, box->area.top - grow, box->area.width + grow + grow, box->area.height + grow + grow};
    struct render_box_style style = {{corner, corner, corner, corner}, grow, ripple ? colour : (struct render_colour){0}, colour};
    struct render_list *list = target->canvas.list;
    uint32_t before = list->count;
    if ((ripple || grow > 0) && colour.alpha > 0 && render_list_box(list, &area, &style) && ripple && list->count > before) {
        struct render_point centre = {
            ripple_axis(area.left, area.width, effect->point == UINT32_MAX ? UINT32_MAX : sdk_left(effect->point), target->scale),
            ripple_axis(area.top, area.height, effect->point == UINT32_MAX ? UINT32_MAX : sdk_top(effect->point), target->scale)};
        struct render_instance *item = &list->items[list->count - 1];
        item->extra[render_left] = (float)(centre.left + list->shift_left) / (float)render_subpixels;
        item->extra[render_top] = (float)(centre.top + list->shift_top) / (float)render_subpixels;
        item->extra[render_right] = ripple_radius(&area, centre, effect->progress);
    }
}

static void paint_rect(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw, uint32_t index) {
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    struct render_box_style style = paint_box_style(draw->style, target->scale);
    if (draw->text_length != 0) {
        struct render_box_style from = paint_box_style(draw->text_length >> jui_motion_style_shift, target->scale);
        style.fill = mixed(from.fill, style.fill, draw->text_length & jui_motion_mask);
        style.border = mixed(from.border, style.border, draw->text_length & jui_motion_mask);
        style.border_width = style.border_width > from.border_width ? style.border_width : from.border_width;
    }
    paint_lift(target->canvas.list, draw->style, target->scale, &area);
    render_list_box(target->canvas.list, &area, &style);
    if (frame->ways.effect.kind != jui_way_effect_none && frame->ways.effect.draw == index) {
        struct effect_box box = {area, style, draw->style};
        paint_effect(target, &frame->ways.effect, &box);
    }
    paint_check_mark(target, draw->style, &area);
    if (paint_outline(draw->style, target->scale, &area, &style)) {
        render_list_box(target->canvas.list, &area, &style);
    }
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
                              paint_ink(style)};
    return icons_draw(&target->canvas, target->fonts.icons, mark);
}

static void paint_plain(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw, uint32_t index) {
    uint32_t kind = draw->kind;
    if (kind == jui_draw_rect) {
        paint_rect(target, frame, draw, index);
    } else if (kind == jui_draw_image) {
        paint_picture(target, draw, index);
    } else if (kind == jui_draw_scrim) {
        paint_faint(draw->style < jui_motion_full ? jui_motion_full - draw->style : 0);
        paint_scrim(target);
    } else if (kind >= jui_draw_stroke && kind <= jui_draw_arc) {
        paint_shape(target, frame, draw);
    }
}

static uint32_t paint_kind(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw, uint32_t index) {
    if (draw->kind == jui_draw_text) {
        return paint_text(target, frame, draw);
    }
    if (draw->kind == jui_draw_icon) {
        return paint_icon(target, draw);
    }
    paint_plain(target, frame, draw, index);
    return 0;
}

static uint32_t paint_draw(struct paint_target *target, const JuiFrame *frame, uint32_t index) {
    const JuiDraw *draw = &frame->draws[index];
    clip_to(target, frame, draw);
    struct render_area origin = shifted(frame, draw, (struct render_area){0, 0, 0, 0}, target->scale);
    render_list_shift(target->canvas.list, origin.left, origin.top);
    uint32_t missing = paint_kind(target, frame, draw, index);
    render_list_shift(target->canvas.list, 0, 0);
    return missing;
}

static uint32_t share_before(const JuiFrame *frame, uint32_t index) {
    uint32_t share = jui_motion_full;
    for (uint32_t i = 0; i < index; i++) {
        share = frame->draws[i].kind == jui_draw_way ? frame->draws[i].style : share;
    }
    return share;
}

static uint32_t paint_step(struct paint_target *target, const JuiFrame *frame, uint32_t index, uint32_t layer) {
    if (index == 0 || frame->draws[index].kind == jui_draw_way) {
        paint_faint(share_before(frame, index + 1));
    }
    return (frame->draws[index].clip & jui_clip_layer) == layer ? paint_draw(target, frame, index) : 0;
}

uint32_t paint_frame(struct paint_target *target, const JuiFrame *frame) {
    struct render_list *list = target->canvas.list;
    uint32_t draws = frame->draw_count < jui_draw_cap ? frame->draw_count : jui_draw_cap;
    uint32_t missing = 0;
    uint32_t step = list->next.step;
    list->line = list->next.line;
    paint_faint(share_before(frame, step < draws ? step : step - draws));
    while (step < draws + draws && !render_list_filled(list)) {
        uint32_t index = step < draws ? step : step - draws;
        uint32_t layer = step < draws ? 0 : jui_clip_layer;
        missing += paint_step(target, frame, index, layer);
        step++;
        list->line = 0;
        render_list_place(list, step, 0, 0);
    }
    paint_faint(jui_motion_full);
    render_list_clip(list, NULL);
    return missing;
}
