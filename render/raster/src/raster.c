#include "render/raster/raster.h"

#include <string.h>
#include "render/shade/shade.h"

static const float byte_maximum = 255.0f;
static const float half = 0.5f;
static const uint64_t digest_basis = 14695981039346656037u;

static uint8_t strip_pixels[(size_t)raster_strip_rows * raster_width_limit * raster_pixel_bytes];

struct pixel_span {
    uint32_t first;
    uint32_t end;
};

static uint32_t clamped(int32_t value, uint32_t low, uint32_t high) {
    if (value < (int32_t)low) {
        return low;
    }
    return value > (int32_t)high ? high : (uint32_t)value;
}

static struct pixel_span span_of(float start, float end, uint32_t low, uint32_t high) {
    struct pixel_span span = {clamped(shade_ceiling(start - half), low, high), clamped(shade_ceiling(end - half), low, high)};
    return span;
}

static float growth_of(const struct render_instance *instance) {
    return instance->params[render_param_kind] < (float)render_kind_shadow - half ? 1.0f : 0.0f;
}

static struct pixel_span axis_span(const struct render_instance *instance, uint32_t axis, uint32_t low, uint32_t high) {
    float grow = growth_of(instance);
    float origin = instance->rect[axis] - grow;
    float start = origin > instance->clip[axis] ? origin : instance->clip[axis];
    float end = origin + (instance->rect[axis + render_width] + grow + grow);
    end = end < instance->clip[axis + render_right] ? end : instance->clip[axis + render_right];
    return span_of(start, end, low, high);
}

static void blend(uint8_t *pixel, const float *colour) {
    float keep = 1.0f - colour[render_alpha];
    for (uint32_t index = 0; index < raster_pixel_bytes; index++) {
        pixel[index] = shade_byte(colour[index] + (float)pixel[index] / byte_maximum * keep);
    }
}

static void raster_instance(const struct render_instance *instance, const struct render_atlas *atlas, struct raster_rows *rows) {
    struct pixel_span across = axis_span(instance, render_left, 0, rows->width);
    struct pixel_span down = axis_span(instance, render_top, rows->first, rows->first + rows->count);
    float colour[render_colour_size];
    for (uint32_t row = down.first; row < down.end; row++) {
        uint8_t *line = rows->pixels + (size_t)(row - rows->first) * rows->width * raster_pixel_bytes;
        for (uint32_t column = across.first; column < across.end; column++) {
            struct shade_point centre = {(float)column + half, (float)row + half};
            shade_instance(instance, atlas, centre, colour);
            blend(line + (size_t)column * raster_pixel_bytes, colour);
        }
    }
}

void raster_over(const struct render_list *list, const struct render_atlas *atlas, struct raster_rows *rows) {
    for (uint32_t index = 0; index < list->count; index++) {
        raster_instance(&list->items[index], atlas, rows);
    }
}

static uint8_t premultiplied(uint8_t channel, uint8_t alpha) {
    return shade_byte((float)channel / byte_maximum * ((float)alpha / byte_maximum));
}

void raster_rows(const struct render_list *list, const struct render_atlas *atlas, struct raster_rows *rows) {
    struct render_colour clear = list->clear;
    uint8_t pixel[raster_pixel_bytes] = {premultiplied(clear.red, clear.alpha), premultiplied(clear.green, clear.alpha),
                                         premultiplied(clear.blue, clear.alpha), clear.alpha};
    size_t count = (size_t)rows->width * rows->count;
    for (size_t index = 0; index < count; index++) {
        memcpy(rows->pixels + index * raster_pixel_bytes, pixel, sizeof pixel);
    }
    raster_over(list, atlas, rows);
}

uint64_t raster_frame_digest(const struct render_list *list, const struct render_atlas *atlas) {
    uint32_t width = list->surface.width < raster_width_limit ? list->surface.width : raster_width_limit;
    uint64_t digest = digest_basis;
    for (uint32_t first = 0; first < list->surface.height; first += raster_strip_rows) {
        uint32_t count = list->surface.height - first < raster_strip_rows ? list->surface.height - first : raster_strip_rows;
        struct raster_rows rows = {strip_pixels, width, first, count};
        raster_rows(list, atlas, &rows);
        digest = render_digest(digest, strip_pixels, (size_t)width * count * raster_pixel_bytes);
    }
    return digest;
}
