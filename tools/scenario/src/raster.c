#include <string.h>

#include "core/draw/cpu.h"
#include "tools/scenario/fonts/fonts.h"
#include "render/raster/raster.h"
#include "runner.h"

enum {
    colour_channels = 3
};

static uint8_t strip[(size_t)raster_strip_rows * raster_width_limit * raster_pixel_bytes];
static uint8_t line[(size_t)raster_width_limit * colour_channels];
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
    struct render_atlas view = jui_draw_cpu_view();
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
        opened = jui_draw_cpu_open(&drawing) && scenario_fonts_load();
    }
    return opened;
}

bool runner_raster(const JuiEngine *engine, const char *path) {
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    if (surface.width == 0 || surface.height == 0 || surface.width > raster_width_limit || !runner_fonts()) {
        return false;
    }
    if (!jui_draw_cpu_settle(&drawing, engine)) {
        return false;
    }
    FILE *file = fopen(path, "wb");
    bool done = file != 0 && write_image(file, surface.width, surface.height);
    return file != 0 && fclose(file) == 0 && done;
}
