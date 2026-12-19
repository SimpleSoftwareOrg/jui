#include <string.h>

#include "core/draw/cpu.h"
#include "runner.h"

enum {
    picture_rows = jui_draw_cpu_atlas_side / jui_draw_image_band_share,
    checker_shift = 3,
    channel_top = 255,
    dark_share = 3,
    dark_whole = 4,
    half_bits = 16,
    half_mask = 65535,
    fnv_prime = 16777619u
};

static const uint32_t fnv_basis = 2166136261u;
static uint8_t picture[(size_t)jui_draw_cpu_atlas_side * picture_rows * images_texel_bytes];

static bool starts_with(JuiBytes url, const char *prefix) {
    size_t length = strlen(prefix);
    return url.length >= length && memcmp(url.bytes, prefix, length) == 0;
}

static uint32_t tint_of(JuiBytes url) {
    uint32_t hash = fnv_basis;
    for (uint32_t i = 0; i < url.length; i++) {
        hash = (hash ^ url.bytes[i]) * fnv_prime;
    }
    return hash;
}

static uint8_t shade(uint32_t value, bool dark) {
    return (uint8_t)(dark ? value * dark_share / dark_whole : value);
}

static void fill_row(uint32_t tint, uint32_t width, uint32_t height, uint32_t row) {
    uint8_t *line = picture + (size_t)row * width * images_texel_bytes;
    uint32_t green = row * channel_top / (height > 1 ? height - 1 : 1);
    for (uint32_t column = 0; column < width; column++) {
        bool dark = (((column >> checker_shift) + (row >> checker_shift)) & 1) != 0;
        uint8_t *pixel = line + (size_t)column * images_texel_bytes;
        pixel[0] = shade(column * channel_top / (width > 1 ? width - 1 : 1), dark);
        pixel[1] = shade(green, dark);
        pixel[2] = shade(tint & channel_top, dark);
        pixel[3] = channel_top;
    }
}

static bool deliver(JuiDrawing *drawing, const JuiImageRequest *request) {
    uint32_t width = request->size & half_mask;
    uint32_t height = request->size >> half_bits;
    bool fits = width > 0 && height > 0 && (size_t)width * height * images_texel_bytes <= sizeof picture;
    if (starts_with(request->url, "broken:")) {
        return jui_draw_image_ready(drawing, request->origin, request->size, 0);
    }
    if (!starts_with(request->url, "pattern:") || !fits) {
        return false;
    }
    for (uint32_t row = 0; row < height; row++) {
        fill_row(tint_of(request->url), width, height, row);
    }
    return jui_draw_cpu_image(drawing, request, picture);
}

bool runner_pictures(JuiDrawing *drawing, const JuiEngine *engine) {
    JuiImageRequest request;
    bool changed = false;
    while (jui_draw_image_request(drawing, engine, &request)) {
        changed = deliver(drawing, &request) || changed;
    }
    return changed;
}
