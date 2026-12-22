#include <string.h>

#include "core/draw/cpu.h"
#include "tools/scenario/fonts/fonts.h"
#include "render/raster/raster.h"
#include "runner.h"

enum {
    colour_channels = 3,
    frame_pixel_cap = 4194304
};

static uint8_t frame[(size_t)frame_pixel_cap * raster_pixel_bytes];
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

static bool write_image(FILE *file, const struct raster_rows *rows) {
    return fprintf(file, "P6\n%u %u\n255\n", rows->width, rows->count) > 0 && write_rows(file, rows);
}

bool runner_fonts(void) {
    if (!opened) {
        opened = runner_still_open() && scenario_fonts_load() && runner_contrast_open() && scenario_fonts_load() && jui_draw_cpu_open(&drawing) && scenario_fonts_load();
    }
    return opened;
}

static bool raster_frame(const JuiEngine *engine, struct raster_rows *rows) {
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    bool fits = surface.width <= raster_width_limit && (uint64_t)surface.width * surface.height <= frame_pixel_cap;
    if (surface.width == 0 || surface.height == 0 || !fits || !runner_fonts()) {
        return false;
    }
    struct raster_rows whole = {frame, surface.width, 0, surface.height};
    *rows = whole;
    bool settled = jui_draw_cpu_settle(&drawing, engine);
    settled = settled && (!runner_pictures(&drawing, engine) || jui_draw_cpu_settle(&drawing, engine));
    return settled && jui_draw_cpu_raster(&drawing, engine, rows);
}

bool runner_raster(const JuiEngine *engine, const char *path) {
    struct raster_rows rows;
    if (!raster_frame(engine, &rows)) {
        return false;
    }
    FILE *file = fopen(path, "wb");
    bool done = file != 0 && write_image(file, &rows);
    done = file != 0 && fclose(file) == 0 && done;
    return done && (!runner_frames_wanted() || runner_frame_write(&drawing, engine, &rows, path));
}
