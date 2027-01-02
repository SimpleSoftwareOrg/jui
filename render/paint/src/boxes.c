#include <string.h>

#include "core/frame/motion.h"
#include "core/host/host.h"
#include "render/paint/src/internal.h"
#include "rt/conv.h"
#include "theme/theme_axes.h"

enum mark_geometry {
    tick_start_across = 27,
    tick_start_down = 52,
    tick_corner_across = 44,
    tick_corner_down = 70,
    tick_end_across = 75,
    tick_end_down = 32,
    bar_start_across = 25,
    bar_end_across = 75,
    bar_down = 50,
    mark_percent = 100,
    mark_pen_divisor = 8,
    dot_middle = 50,
    dot_pens = 3,
    tick_points = 3,
    bar_points = 2,
    mark_axes = 2,
    mark_dot = 2,
    mark_kinds = 3
};

enum { variant_mask = 0xFF, word_bytes = 4, alpha_byte = 0, blue_byte = 1, green_byte = 2, red_byte = 3, pixel_mask = 0xFFFF, sigma_share = 2 };
enum { lift_begins = 192 };

struct render_colour paint_colour(uint32_t token) {
    if (token == paint_black) {
        return (struct render_colour){0, 0, 0, UINT8_MAX};
    }
    if (token >= sdk_token_count) {
        return (struct render_colour){0, 0, 0, 0};
    }
    return paint_rgba(jui_host_token(token));
}

static uint32_t faint = jui_motion_full;

void paint_faint(uint32_t share) {
    faint = share;
}

static uint8_t fainter(uint8_t alpha) {
    return conv_low_u8(alpha * faint / jui_motion_full);
}

struct render_colour paint_rgba(uint32_t value) {
    uint8_t bytes[word_bytes];
    memcpy(bytes, &value, sizeof bytes);
    return (struct render_colour){bytes[red_byte], bytes[green_byte], bytes[blue_byte], fainter(bytes[alpha_byte])};
}

int32_t paint_scaled(uint32_t pixels, int32_t scale) {
    int32_t bounded = scale < 0 ? 0 : (scale > paint_scale_limit ? paint_scale_limit : scale);
    return (int32_t)(pixels & pixel_mask) * render_subpixels * bounded / paint_scale_unit;
}

static uint8_t chosen(uint8_t base, uint8_t variant) {
    return variant == paint_keep ? base : variant;
}

static uint8_t error_colour(const struct paint_look *look, uint32_t variants) {
    if ((variants & sdk_variant_pressed) != 0) {
        return sdk_token_color_error_active;
    }
    if ((variants & sdk_variant_hover) != 0) {
        return sdk_token_color_error_hover;
    }
    bool ink = look->border == sdk_token_color_text || look->border == sdk_token_color_warning_text;
    return ink ? sdk_token_color_error_text : sdk_token_color_error;
}

static void settle(const struct paint_look *look, uint32_t variants, uint8_t *fill, uint8_t *border) {
    if ((variants & sdk_variant_error) != 0) {
        uint8_t red = error_colour(look, variants);
        *fill = look->border == paint_none && look->fill == sdk_token_color_primary ? red : *fill;
        *border = *border != paint_none ? red : paint_none;
    }
    if ((variants & sdk_variant_disabled) != 0) {
        *fill = look->fill == paint_none ? paint_none : sdk_token_color_fill_hover;
        *border = look->border == paint_none ? paint_none : sdk_token_color_border;
    }
}

static void pick(const struct paint_look *look, uint32_t variants, uint8_t *fill, uint8_t *border) {
    *fill = look->fill;
    *border = look->border;
    if ((variants & sdk_variant_hover) != 0) {
        *fill = chosen(*fill, look->hover_fill);
        *border = chosen(*border, look->hover_border);
    }
    if ((variants & sdk_variant_pressed) != 0) {
        *fill = chosen(*fill, look->pressed_fill);
        *border = chosen(*border, look->pressed_border);
    }
    if ((variants & sdk_variant_focused) != 0) {
        *border = chosen(*border, look->focus_border);
    }
    settle(look, variants, fill, border);
}

static bool ringed(uint32_t box) {
    uint32_t kind = box & variant_mask;
    return (kind == sdk_box_radio_off || kind == sdk_box_radio_on) && jui_host_theme_id() == JUI_THEME_ID_MATERIAL;
}

struct render_box_style paint_box_style(uint32_t box, int32_t scale) {
    uint32_t kind = (box & variant_mask) < sdk_box_count ? box & variant_mask : sdk_box_placeholder;
    bool ring = ringed(box);
    const struct paint_look *look = &paint_looks[ring && kind == sdk_box_radio_on ? paint_look_ring : kind];
    uint8_t fill = 0;
    uint8_t border = 0;
    pick(look, (box >> sdk_variant_shift) & variant_mask, &fill, &border);
    int32_t radius = look->radius != 0 ? paint_scaled(jui_host_token(look->radius), scale) : 0;
    struct render_box_style style = {{radius, radius, radius, radius}, 0, paint_colour(fill), paint_colour(border)};
    style.border_width = border == paint_none ? 0 : paint_scaled(jui_host_token(look->width) << (ring ? 1 : 0), scale);
    return style;
}

static bool outlined(uint32_t box) {
    uint32_t variants = (box >> sdk_variant_shift) & variant_mask;
    bool focused = (variants & sdk_variant_focused) != 0;
    return focused && (box & variant_mask) != sdk_box_focus_ring;
}

bool paint_outline(uint32_t box, int32_t scale, struct render_area *area, struct render_box_style *style) {
    if (!outlined(box)) {
        return false;
    }
    int32_t width = paint_scaled(jui_host_token(sdk_token_focus_width), scale);
    int32_t gap = paint_scaled(jui_host_token(sdk_token_border_width), scale) + width;
    int32_t radius = style->radii[0] > 0 ? style->radii[0] + gap : 0;
    *area = (struct render_area){area->left - gap, area->top - gap, area->width + gap + gap, area->height + gap + gap};
    *style = (struct render_box_style){{radius, radius, radius, radius}, width, paint_rgba(0), paint_colour(sdk_token_color_focus)};
    return true;
}

static struct render_point mark_point(const struct render_area *area, const uint8_t *place) {
    struct render_point point = {area->left + area->width * place[0] / mark_percent, area->top + area->height * place[1] / mark_percent};
    return point;
}

static struct render_colour mark_colour(uint32_t box) {
    bool disabled = (((box >> sdk_variant_shift) & variant_mask) & sdk_variant_disabled) != 0;
    return paint_colour(disabled ? sdk_token_color_text_placeholder : sdk_token_color_text_inverse);
}

static bool mark_points(uint32_t mark, const struct render_area *area, struct render_point *points) {
    static const uint8_t places[mark_kinds][tick_points][mark_axes] = {
        {{tick_start_across, tick_start_down}, {tick_corner_across, tick_corner_down}, {tick_end_across, tick_end_down}},
        {{bar_start_across, bar_down}, {bar_end_across, bar_down}},
        {{dot_middle, dot_middle}, {dot_middle, dot_middle}}};
    for (uint32_t i = 0; i < tick_points && mark < mark_kinds; i++) {
        points[i] = mark_point(area, places[mark][i]);
    }
    return mark < mark_kinds;
}

void paint_check_mark(struct paint_target *target, uint32_t box, const struct render_area *area, struct render_colour rim) {
    uint32_t kind = box & variant_mask;
    int32_t dot = kind == sdk_box_radio_on ? 1 : 0;
    struct render_point points[tick_points];
    if (!mark_points(dot != 0 ? mark_dot : kind - sdk_box_check_mark, area, points)) {
        return;
    }
    points[1].left += dot;
    bool ring = ringed(box);
    struct render_path path = {points, kind == sdk_box_check_mark ? tick_points : bar_points, false, NULL, {1, 1}};
    int32_t side = area->width < area->height ? area->width : area->height;
    int32_t pen = side * (dot != 0 ? dot_pens + (ring ? 1 : 0) : 1) / mark_pen_divisor;
    pen = pen > render_subpixels ? pen : render_subpixels;
    struct render_stroke_style style = {pen, 0, 0, 0, render_cap_round, render_join_round, ring ? rim : mark_colour(box)};
    (void)render_list_stroke(target->canvas.list, &path, &style);
}

static int32_t signed_scaled(int32_t pixels, int32_t scale) {
    int32_t positive = pixels < 0 ? -pixels : pixels;
    uint32_t magnitude = 0;
    memcpy(&magnitude, &positive, sizeof magnitude);
    int32_t size = paint_scaled(magnitude, scale);
    return pixels < 0 ? -size : size;
}

static void lift_layer(struct render_list *list, const JuiHostShadow *layer, int32_t scale, const struct render_area *area) {
    int32_t spread = signed_scaled(layer->spread, scale);
    int32_t radius = paint_scaled(jui_host_token(sdk_token_radius), scale) + spread;
    struct render_area cast = {area->left + signed_scaled(layer->across, scale) - spread, area->top + signed_scaled(layer->down, scale) - spread,
                               area->width + spread * sigma_share, area->height + spread * sigma_share};
    struct render_shadow_style style = {radius > 0 ? radius : 0, signed_scaled(layer->blur, scale) / sigma_share, paint_rgba(layer->colour)};
    style.colour.alpha = faint > lift_begins ? conv_low_u8(style.colour.alpha * (faint - lift_begins) / (jui_motion_full - lift_begins)) : 0;
    if (style.colour.alpha > 0 && cast.width > 0 && cast.height > 0) {
        (void)render_list_shadow(list, &cast, &style);
    }
}

void paint_lift(struct render_list *list, uint32_t box, int32_t scale, const struct render_area *area) {
    JuiHostShadow layer;
    for (uint32_t i = 0; (box & variant_mask) == sdk_box_popup && jui_host_shadow(i, &layer); i++) {
        lift_layer(list, &layer, scale, area);
    }
}
