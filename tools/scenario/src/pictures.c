#include <string.h>

#include "core/draw/cpu.h"
#include "runner.h"

enum {
    picture_rows = jui_draw_cpu_atlas_side / jui_draw_image_band_share,
    checker_shift = 3,
    channel_top = 255,
    dark_share = 3,
    dark_whole = 4,
    ten = 10,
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

typedef struct {
    uint32_t width;
    uint32_t height;
    int64_t left;
    int64_t top;
    int64_t drawn_width;
    int64_t drawn_height;
} Placed;

static uint32_t number(JuiBytes url, size_t *position) {
    uint32_t value = 0;
    for (; *position < url.length && url.bytes[*position] >= '0' && url.bytes[*position] <= '9' && value < half_mask; (*position)++) {
        value = value * ten + url.bytes[*position] - '0';
    }
    return value;
}

static bool natural_size(JuiBytes url, uint32_t *width, uint32_t *height) {
    size_t position = sizeof "pattern:" - 1;
    *width = number(url, &position);
    if (position >= url.length || url.bytes[position] != 'x') {
        return false;
    }
    position++;
    *height = number(url, &position);
    return *width > 0 && *height > 0;
}

static Placed placed_of(const JuiImageRequest *request) {
    Placed placed = {request->size & half_mask, request->size >> half_bits, 0, 0, 0, 0};
    uint32_t width = placed.width;
    uint32_t height = placed.height;
    placed.drawn_width = width;
    placed.drawn_height = height;
    if (request->fit == sdk_fit_fill || !natural_size(request->url, &width, &height)) {
        return placed;
    }
    bool wide = (uint64_t)width * placed.height >= (uint64_t)height * placed.width;
    bool across = request->fit == sdk_fit_cover ? !wide : wide;
    uint64_t over = across ? placed.width : placed.height;
    uint64_t under = across ? width : height;
    bool natural = request->fit == sdk_fit_none || (request->fit == sdk_fit_scale_down && placed.width * under <= over * request->box_width);
    if (natural && request->box_width > 0) {
        over = placed.width;
        under = request->box_width;
    }
    placed.drawn_width = (int64_t)(width * over / under);
    placed.drawn_height = (int64_t)(height * over / under);
    placed.left = ((int64_t)placed.width - placed.drawn_width) / 2;
    placed.top = ((int64_t)placed.height - placed.drawn_height) / 2;
    return placed;
}

static void fill_row(uint32_t tint, const Placed *placed, uint32_t row) {
    uint8_t *line = picture + (size_t)row * placed->width * images_texel_bytes;
    int64_t down = (int64_t)row - placed->top;
    for (uint32_t column = 0; column < placed->width; column++) {
        uint8_t *pixel = line + (size_t)column * images_texel_bytes;
        int64_t across = (int64_t)column - placed->left;
        if (across < 0 || down < 0 || across >= placed->drawn_width || down >= placed->drawn_height) {
            memset(pixel, 0, images_texel_bytes);
            continue;
        }
        bool dark = (((across >> checker_shift) + (down >> checker_shift)) & 1) != 0;
        pixel[0] = shade((uint32_t)(across * channel_top / (placed->drawn_width > 1 ? placed->drawn_width - 1 : 1)), dark);
        pixel[1] = shade((uint32_t)(down * channel_top / (placed->drawn_height > 1 ? placed->drawn_height - 1 : 1)), dark);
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
    Placed placed = placed_of(request);
    for (uint32_t row = 0; row < height; row++) {
        fill_row(tint_of(request->url), &placed, row);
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
