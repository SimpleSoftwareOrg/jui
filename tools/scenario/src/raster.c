#include <string.h>

#include "core/skin/skin.h"
#include "render/raster/raster.h"
#include "runner.h"

enum {
    instance_capacity = 8192,
    colour_channels = 3
};

static struct render_instance instances[instance_capacity];
static struct render_list list;
static uint8_t strip[(size_t)raster_strip_rows * raster_width_limit * raster_pixel_bytes];
static uint8_t line[(size_t)raster_width_limit * colour_channels];
static const uint8_t blank_texel = 0;
static const struct render_atlas blank_atlas = {&blank_texel, 1, 1};

static bool write_rows(FILE *file, const struct raster_rows *rows) {
    bool done = true;
    for (uint32_t row = 0; row < rows->count && done; row++) {
        const uint8_t *pixels = rows->pixels + (size_t)row * rows->width * raster_pixel_bytes;
        for (uint32_t column = 0; column < rows->width; column++) {
            memcpy(line + (size_t)column * colour_channels, pixels + (size_t)column * raster_pixel_bytes, colour_channels);
        }
        done = fwrite(line, colour_channels, rows->width, file) == rows->width;
    }
    return done;
}

static bool write_image(FILE *file, uint32_t width, uint32_t height) {
    bool done = fprintf(file, "P6\n%u %u\n255\n", width, height) > 0;
    for (uint32_t first = 0; first < height && done; first += raster_strip_rows) {
        uint32_t count = height - first < raster_strip_rows ? height - first : raster_strip_rows;
        struct raster_rows rows = {strip, width, first, count};
        raster_rows(&list, &blank_atlas, &rows);
        done = write_rows(file, &rows);
    }
    return done;
}

bool runner_raster(const JuiEngine *engine, const char *path) {
    uint32_t scale = engine->scale > 0 ? engine->scale : jui_scale_unit;
    uint32_t width = sdk_width(engine->viewport) * scale / jui_scale_unit;
    uint32_t height = sdk_height(engine->viewport) * scale / jui_scale_unit;
    struct render_surface surface = {width, height, 1, 1};
    render_list_reset(&list, instances, instance_capacity, &surface);
    if (width == 0 || height == 0 || width > raster_width_limit || !jui_skin_paint(engine, &list)) {
        return false;
    }
    FILE *file = fopen(path, "wb");
    bool done = file != 0 && write_image(file, width, height);
    return file != 0 && fclose(file) == 0 && done;
}
