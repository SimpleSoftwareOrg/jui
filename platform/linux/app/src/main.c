#define _GNU_SOURCE 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"

enum { milliseconds = 1000, nanoseconds_per_ms = 1000000, pixel_bytes = 4, red = 0, blue = 2 };

static struct app_state app;
static uint8_t atlas_texels[app_atlas_side * app_atlas_side * text_atlas_texel_bytes];

static int64_t now_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec * milliseconds + now.tv_nsec / nanoseconds_per_ms;
}

static void swap_channels(uint8_t *pixels, size_t count) {
    for (size_t index = 0; index < count; index++) {
        uint8_t *texel = pixels + index * pixel_bytes;
        uint8_t kept = texel[red];
        texel[red] = texel[blue];
        texel[blue] = kept;
    }
}

static void save(const char *path, const uint8_t *pixels, struct wayland_size size) {
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return;
    }
    fprintf(file, "P6 %d %d 255\n", size.buffer_width, size.buffer_height);
    for (size_t index = 0; index < (size_t)size.buffer_width * (size_t)size.buffer_height; index++) {
        const uint8_t *texel = pixels + index * pixel_bytes;
        uint8_t colour[3] = {texel[blue], texel[1], texel[red]};
        fwrite(colour, 1, sizeof colour, file);
    }
    fclose(file);
}

static void draw_frame(const char *screenshot) {
    struct wayland_size size = wayland_size(app.window);
    uint8_t *pixels = wayland_pixels(app.window);
    if (pixels == NULL) {
        return;
    }
    app.size = size;
    app_paint(&app);
    if (app.missing > 0) {
        text_atlas_step(&app.atlas, app_glyphs_per_frame);
        app_paint(&app);
    }
    if (app.cpu || !app_render_vulkan(&app, pixels)) {
        app.cpu = true;
        app_render_cpu(&app, pixels);
    }
    swap_channels(pixels, (size_t)size.buffer_width * (size_t)size.buffer_height);
    if (screenshot != NULL && app.missing == 0) {
        save(screenshot, pixels, size);
    }
    wayland_present(app.window);
    app.dirty = false;
    app.frames++;
}

static void run(uint32_t frame_limit, const char *screenshot) {
    struct wayland_input input;
    while (app.running && !wayland_closed(app.window)) {
        bool wants = app.dirty || app.missing > 0;
        int32_t wait = wants && wayland_ready(app.window) ? 0 : wayland_wait_ms(app.window);
        if (!wayland_dispatch(app.window, wait)) {
            break;
        }
        app.now = now_ms();
        while (wayland_next_input(app.window, &input)) {
            app_input(&app, &input);
        }
        struct wayland_size size = wayland_size(app.window);
        app.dirty = app.dirty || size.buffer_width != app.size.buffer_width || size.buffer_height != app.size.buffer_height;
        if ((app.dirty || app.missing > 0) && wayland_ready(app.window)) {
            draw_frame(app.frames + 1 >= frame_limit ? screenshot : NULL);
        }
        app.running = app.running && app.frames < frame_limit;
        app.dirty = app.dirty || frame_limit != UINT32_MAX;
    }
}

int main(int argc, char **argv) {
    uint32_t frame_limit = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 0;
    const char *screenshot = argc > 2 ? argv[2] : NULL;
    app.window = wayland_open("JUI");
    if (app.window == NULL) {
        fprintf(stderr, "jui: no Wayland compositor answered (WAYLAND_DISPLAY, XDG_RUNTIME_DIR)\n");
        return 1;
    }
    if (!text_atlas_reset(&app.atlas, atlas_texels, app_atlas_side) || !app_fonts_open(&app)) {
        fprintf(stderr, "jui: fonts did not open\n");
        return 1;
    }
    app.running = true;
    app.dirty = true;
    app.cpu = getenv("JUI_RASTER") != NULL && strcmp(getenv("JUI_RASTER"), "cpu") == 0;
    app_pin_lavapipe();
    run(frame_limit == 0 ? UINT32_MAX : frame_limit, screenshot);
    uint32_t messages = app_render_stop();
    fprintf(stderr, "jui: %u frames, last %dx%d at %u/120, %s\n", app.frames, app.size.buffer_width, app.size.buffer_height, app.size.scale,
            app.cpu ? "CPU rasteriser" : "Vulkan");
    wayland_close(app.window);
    bool short_run = frame_limit != 0 && app.frames < frame_limit;
    return messages > 0 || short_run ? 1 : 0;
}
