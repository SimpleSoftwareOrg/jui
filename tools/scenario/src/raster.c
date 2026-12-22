#include <string.h>

#include "core/draw/cpu.h"
#include "tools/scenario/fonts/fonts.h"
#include "render/raster/raster.h"
#include "runner.h"

enum {
    colour_channels = 3
};

static uint8_t band[(size_t)band_pixels * raster_pixel_bytes];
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

bool runner_fonts(void) {
    if (!opened) {
        opened = runner_still_open() && scenario_fonts_load() && runner_contrast_open() && scenario_fonts_load() && jui_draw_cpu_open(&drawing) && scenario_fonts_load();
    }
    return opened;
}

static bool refused(const char *path, const struct render_surface *surface, const char *reason) {
    fprintf(stderr, "no picture %s of %u x %u pixels: %s\n", path, surface->width, surface->height, reason);
    return false;
}

static bool settled(const JuiEngine *engine) {
    bool done = jui_draw_cpu_settle(&drawing, engine);
    return done && (!runner_pictures(&drawing, engine) || jui_draw_cpu_settle(&drawing, engine));
}

static bool write_image(FILE *file, const JuiEngine *engine, struct raster_rows *rows, uint32_t height) {
    uint32_t most = runner_band_rows("JUI_BAND_ROWS", rows->width);
    bool done = fprintf(file, "P6\n%u %u\n255\n", rows->width, height) > 0;
    for (uint32_t first = 0; first < height && done; first += most) {
        rows->first = first;
        rows->count = height - first < most ? height - first : most;
        done = jui_draw_cpu_raster(&drawing, engine, rows) && write_rows(file, rows);
    }
    return done;
}

bool runner_raster(const JuiEngine *engine, const char *path) {
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    if (surface.width == 0 || surface.height == 0 || surface.width > raster_width_limit) {
        return refused(path, &surface, "it must have pixels and be at most 3840 wide");
    }
    if (!runner_fonts() || !settled(engine)) {
        return refused(path, &surface, "the frame could not be drawn");
    }
    struct raster_rows rows = {band, surface.width, 0, 0};
    FILE *file = fopen(path, "wb");
    bool done = file != 0 && write_image(file, engine, &rows, surface.height);
    done = file != 0 && fclose(file) == 0 && done;
    if (!done) {
        return refused(path, &surface, "it could not be drawn or written");
    }
    if (!runner_frames_wanted()) {
        return true;
    }
    if (rows.first > 0) {
        return refused(path, &surface, "a frame for the GPU comparison has at most 4194304 pixels");
    }
    return runner_frame_write(&drawing, engine, &rows, path);
}
