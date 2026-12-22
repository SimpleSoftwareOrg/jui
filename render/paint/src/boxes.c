#include <string.h>

#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum { variant_mask = 0xFF, word_bytes = 4, alpha_byte = 0, blue_byte = 1, green_byte = 2, red_byte = 3, pixel_mask = 0xFFFF, sigma_share = 2 };

struct render_colour paint_colour(uint32_t token) {
    if (token >= sdk_token_count) {
        return (struct render_colour){0, 0, 0, 0};
    }
    return paint_rgba(jui_host_token(token));
}

struct render_colour paint_rgba(uint32_t value) {
    uint8_t bytes[word_bytes];
    memcpy(bytes, &value, sizeof bytes);
    return (struct render_colour){bytes[red_byte], bytes[green_byte], bytes[blue_byte], bytes[alpha_byte]};
}

int32_t paint_scaled(uint32_t pixels, int32_t scale) {
    int32_t bounded = scale < 0 ? 0 : (scale > paint_scale_limit ? paint_scale_limit : scale);
    return (int32_t)(pixels & pixel_mask) * render_subpixels * bounded / paint_scale_unit;
}

static uint8_t chosen(uint8_t base, uint8_t variant) {
    return variant == paint_keep ? base : variant;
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
    if ((variants & sdk_variant_disabled) != 0) {
        *fill = look->fill == paint_none ? paint_none : sdk_token_color_fill_hover;
        *border = look->border == paint_none ? paint_none : sdk_token_color_border;
    }
}

struct render_box_style paint_box_style(uint32_t box, int32_t scale) {
    const struct paint_look *look = &paint_looks[(box & variant_mask) < sdk_box_count ? box & variant_mask : sdk_box_placeholder];
    uint8_t fill = 0;
    uint8_t border = 0;
    pick(look, (box >> sdk_variant_shift) & variant_mask, &fill, &border);
    int32_t radius = look->rounded ? paint_scaled(jui_host_token(sdk_token_radius), scale) : 0;
    struct render_box_style style = {{radius, radius, radius, radius}, 0, paint_colour(fill), paint_colour(border)};
    style.border_width = border == paint_none ? 0 : paint_scaled(jui_host_token(look->width), scale);
    return style;
}

static bool outlined(uint32_t box) {
    uint32_t variants = (box >> sdk_variant_shift) & variant_mask;
    bool focused = (variants & sdk_variant_focused) != 0 && (variants & sdk_variant_disabled) == 0;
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
    if (style.colour.alpha > 0 && cast.width > 0 && cast.height > 0) {
        render_list_shadow(list, &cast, &style);
    }
}

void paint_lift(struct render_list *list, uint32_t box, int32_t scale, const struct render_area *area) {
    JuiHostShadow layer;
    for (uint32_t i = 0; (box & variant_mask) == sdk_box_popup && jui_host_shadow(i, &layer); i++) {
        lift_layer(list, &layer, scale, area);
    }
}
