#include "skin.h"

#include "core/host/host.h"

enum {
    red_shift = 24,
    green_shift = 16,
    blue_shift = 8,
    channel_mask = 255,
    int_bits = 31,
    scale_limit = 8192
};

static uint8_t channel(uint32_t colour, uint32_t shift) {
    uint8_t byte = colour >> shift & channel_mask;
    return byte;
}

struct render_colour skin_colour(uint32_t token) {
    uint32_t colour = token < sdk_token_count ? jui_host_token(token) : 0;
    struct render_colour result = {channel(colour, red_shift), channel(colour, green_shift), channel(colour, blue_shift), channel(colour, 0)};
    return result;
}

static uint32_t current_scale = jui_scale_unit;

void skin_set_scale(uint32_t scale) {
    current_scale = scale > 0 && scale <= scale_limit ? scale : jui_scale_unit;
}

static int32_t narrowed(uint64_t value) {
    int32_t result = 0;
    for (uint32_t bit = 0; bit < int_bits; bit++) {
        result |= (value >> bit & 1) != 0 ? 1 << bit : 0;
    }
    return value <= INT32_MAX ? result : INT32_MAX;
}

int32_t skin_device(uint32_t value) {
    return narrowed((uint64_t)value * render_subpixels);
}

int32_t skin_pixels(uint32_t value) {
    return narrowed((uint64_t)value * render_subpixels * current_scale / jui_scale_unit);
}

int32_t skin_metric(uint32_t token) {
    return token < sdk_token_count ? skin_pixels(jui_host_token(token)) : 0;
}

struct render_area skin_area(SdkPoint point, SdkSize size) {
    struct render_area area = {skin_pixels(sdk_left(point)), skin_pixels(sdk_top(point)), skin_pixels(sdk_width(size)), skin_pixels(sdk_height(size))};
    return area;
}
