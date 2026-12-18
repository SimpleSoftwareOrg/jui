#include <string.h>

#include "core/core.h"
#include "core/draw/draw.h"
#include "render/raster/raster.h"
#include "runner.h"

enum {
    instance_capacity = 8192,
    colour_channels = 3,
    atlas_side = 1024
};

static struct render_instance instances[instance_capacity];
static uint8_t strip[(size_t)raster_strip_rows * raster_width_limit * raster_pixel_bytes];
static uint8_t line[(size_t)raster_width_limit * colour_channels];
static uint8_t texels[(size_t)atlas_side * atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static JuiDrawing drawing;
static bool opened;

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
    struct render_atlas view = text_atlas_view(&atlas);
    for (uint32_t first = 0; first < height && done; first += raster_strip_rows) {
        uint32_t count = height - first < raster_strip_rows ? height - first : raster_strip_rows;
        struct raster_rows rows = {strip, width, first, count};
        raster_rows(&drawing.list, &view, &rows);
        done = write_rows(file, &rows);
    }
    return done;
}

bool runner_fonts(void) {
    if (!opened) {
        opened = text_atlas_reset(&atlas, texels, atlas_side) && jui_draw_open(&drawing, &atlas, jui_core_font_files());
    }
    return opened;
}

bool runner_raster(const JuiEngine *engine, const char *path) {
    struct render_surface surface = jui_draw_surface(engine, atlas_side);
    if (surface.width == 0 || surface.height == 0 || surface.width > raster_width_limit || !runner_fonts()) {
        return false;
    }
    if (!jui_draw_settle(&drawing, engine, instances, instance_capacity)) {
        return false;
    }
    FILE *file = fopen(path, "wb");
    bool done = file != 0 && write_image(file, surface.width, surface.height);
    return file != 0 && fclose(file) == 0 && done;
}
