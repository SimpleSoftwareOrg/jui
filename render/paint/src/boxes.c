#include <string.h>

#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum { variant_mask = 0xFF, word_bytes = 4, alpha_byte = 0, blue_byte = 1, green_byte = 2, red_byte = 3, low_byte = 0 };
enum { pixel_mask = 0xFFFF, channel_full = 255 };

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

static uint8_t disabled_token(const struct paint_look *look, uint8_t token) {
    return look == &paint_looks[sdk_box_check_on] ? sdk_token_color_text_disabled : token;
}

static uint8_t pick_border(const struct paint_look *look, uint32_t variants) {
    uint8_t border = look->border;
    border = (variants & sdk_variant_hover) != 0 ? chosen(border, look->hover_border) : border;
    border = (variants & sdk_variant_pressed) != 0 ? chosen(border, look->pressed_border) : border;
    border = (variants & sdk_variant_focused) != 0 ? chosen(border, look->focus_border) : border;
    border = (variants & paint_variant_error) != 0 && border != paint_none ? sdk_token_color_error : border;
    return (variants & sdk_variant_disabled) != 0 && border != paint_none ? disabled_token(look, sdk_token_color_border) : border;
}

static uint8_t pick_layer(const struct paint_look *look, uint32_t variants) {
    uint8_t layer = (variants & sdk_variant_hover) != 0 ? chosen(paint_none, look->hover_fill) : paint_none;
    layer = (variants & sdk_variant_pressed) != 0 ? chosen(layer, look->pressed_fill) : layer;
    return (variants & sdk_variant_disabled) != 0 ? paint_none : layer;
}

static uint8_t channel_of(uint32_t value) {
    uint8_t bytes[word_bytes];
    uint32_t bounded = value < channel_full ? value : channel_full;
    memcpy(bytes, &bounded, sizeof bytes);
    return bytes[low_byte];
}

static uint8_t blend(uint32_t top, uint32_t bottom, uint32_t alpha) {
    return channel_of((top * alpha + bottom * (channel_full - alpha)) / channel_full);
}

struct render_colour paint_over(struct render_colour top, struct render_colour bottom) {
    if (bottom.alpha == 0) {
        return top;
    }
    uint32_t alpha = top.alpha + bottom.alpha * (channel_full - top.alpha) / channel_full;
    return (struct render_colour){blend(top.red, bottom.red, top.alpha), blend(top.green, bottom.green, top.alpha),
                                  blend(top.blue, bottom.blue, top.alpha), channel_of(alpha)};
}

static struct render_colour pick_fill(const struct paint_look *look, uint32_t variants) {
    if ((variants & sdk_variant_disabled) != 0) {
        return paint_colour(look->fill == paint_none ? paint_none : disabled_token(look, sdk_token_color_fill_disabled));
    }
    struct render_colour fill = paint_over(paint_colour(pick_layer(look, variants)), paint_colour(look->fill));
    bool pressed = (variants & sdk_variant_pressed) != 0 && look->fill != paint_none && look->presses;
    return pressed ? paint_over(paint_colour(sdk_token_color_fill_hover), fill) : fill;
}

struct render_box_style paint_box_style(uint32_t box, int32_t scale) {
    const struct paint_look *look = &paint_looks[(box & variant_mask) < sdk_box_count ? box & variant_mask : sdk_box_placeholder];
    uint32_t variants = (box >> sdk_variant_shift) & variant_mask;
    uint8_t border = pick_border(look, variants);
    int32_t radius = look->rounded ? paint_scaled(jui_host_token(sdk_token_radius), scale) : 0;
    struct render_box_style style = {{radius, radius, radius, radius}, 0, pick_fill(look, variants), paint_colour(border)};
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
