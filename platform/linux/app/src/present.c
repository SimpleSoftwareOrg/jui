#define _GNU_SOURCE 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "app.h"
#include "platform/linux/vulkan/vulkan_renderer.h"
#include "render/raster/raster.h"

static const char *const lavapipe_icds[] = {"/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "/usr/share/vulkan/icd.d/lvp_icd.json"};

struct present_state {
    bool started;
    bool atlas_ready;
    bool upload_failed;
    uint32_t width;
    uint32_t height;
    uint32_t parts_most;
    uint32_t starts;
    uint32_t resizes;
};

static struct present_state present;
static uint8_t cpu_texels[(size_t)client_atlas_side * client_atlas_side * text_atlas_texel_bytes];

void app_pin_lavapipe(void) {
    if (getenv("VK_DRIVER_FILES") != NULL) {
        return;
    }
    for (size_t index = 0; index < sizeof lavapipe_icds / sizeof lavapipe_icds[0]; index++) {
        if (access(lavapipe_icds[index], R_OK) == 0) {
            setenv("VK_DRIVER_FILES", lavapipe_icds[index], 1);
            setenv("VK_ICD_FILENAMES", lavapipe_icds[index], 1);
            return;
        }
    }
}

static uint32_t content_height(const struct app_state *app) {
    int32_t height = app->size.buffer_height - app_title_pixels(app);
    return height > 0 ? (uint32_t)height : 0u;
}

static bool start_vulkan(struct app_state *app) {
    struct vulkan_renderer_config config = {(uint32_t)app->size.buffer_width, content_height(app), driver_frame_capacity, client_atlas_side,
                                            getenv("JUI_VALIDATE") != NULL, false};
    if (present.started) {
        vulkan_renderer_stop();
    }
    present.started = config.width > 0 && config.height > 0 && vulkan_renderer_start(&config);
    present.width = config.width;
    present.height = config.height;
    present.starts += present.started ? 1u : 0u;
    if (present.started && client_atlas(NULL)) {
        struct vulkan_renderer_report report = vulkan_renderer_report();
        fprintf(stderr, "jui: Vulkan on %s, %ux%u\n", report.device_name, config.width, config.height);
    }
    return present.started;
}

static bool resize_vulkan(struct app_state *app) {
    uint32_t width = (uint32_t)app->size.buffer_width;
    uint32_t height = content_height(app);
    if (present.started && width > 0 && height > 0 && vulkan_renderer_resize(width, height)) {
        present.width = width;
        present.height = height;
        present.resizes++;
        return true;
    }
    return start_vulkan(app);
}

static bool upload_tile(const struct text_atlas_upload *tile) {
    bool uploaded = vulkan_renderer_tile(tile->texels, tile->stride, &tile->area);
    present.upload_failed = present.upload_failed || !uploaded;
    return uploaded;
}

static bool upload_tiles(struct app_state *app) {
    struct text_atlas_upload tile;
    while (client_tile(&tile)) {
        (void)upload_tile(&tile);
    }
    app->again = client_tiles_done() || app->again;
    return !present.upload_failed;
}

static void copy_rows(const struct app_state *app, uint8_t *pixels, const uint8_t *source, uint32_t rows) {
    size_t row_bytes = (size_t)app->size.buffer_width * raster_pixel_bytes;
    uint8_t *target = pixels + (size_t)app_title_pixels(app) * row_bytes;
    memcpy(target, source, row_bytes * rows);
}

static struct render_list framed(const struct render_list *list) {
    struct render_list sized = *list;
    sized.surface.width = present.width;
    sized.surface.height = present.height;
    return sized;
}

static void count_parts(uint32_t parts) {
    present.parts_most = parts > present.parts_most ? parts : present.parts_most;
}

uint32_t app_parts_most(void) {
    return present.parts_most;
}

static const struct render_list *store_parts(const struct render_list *first) {
    const struct render_list *list = first;
    uint32_t parts = driver_parts();
    count_parts(parts);
    for (uint32_t index = 1; index < parts && list != NULL; index++) {
        struct render_list part = framed(list);
        list = vulkan_renderer_part(&part) ? driver_part(index) : NULL;
    }
    return list;
}

static bool content_vulkan(struct app_state *app, uint8_t *pixels) {
    bool resized = !present.started || present.width != (uint32_t)app->size.buffer_width || present.height != content_height(app);
    if (resized && !resize_vulkan(app)) {
        return false;
    }
    present.upload_failed = false;
    const struct render_list *last = store_parts(client_frame_whole(app->now, app->wall, upload_tile));
    if (last == NULL || !upload_tiles(app)) {
        return false;
    }
    struct render_list part = framed(last);
    if (!vulkan_renderer_draw(&part)) {
        return false;
    }
    copy_rows(app, pixels, vulkan_renderer_pixels(), present.height);
    return true;
}

static void content_cpu(struct app_state *app, uint8_t *pixels) {
    if (!present.atlas_ready) {
        present.atlas_ready = client_atlas(cpu_texels);
    }
    const struct render_list *list = client_frame(app->now, app->wall, true);
    struct render_atlas view = {cpu_texels, client_atlas_side, client_atlas_side};
    uint32_t rows = list->surface.height < content_height(app) ? list->surface.height : content_height(app);
    size_t offset = (size_t)app_title_pixels(app) * (size_t)app->size.buffer_width * raster_pixel_bytes;
    struct raster_rows target = {pixels + offset, (uint32_t)app->size.buffer_width, 0, rows};
    raster_rows(list, &view, &target);
    uint32_t parts = driver_parts();
    count_parts(parts);
    for (uint32_t index = 1; index < parts && list != NULL; index++) {
        list = driver_part(index);
        if (list != NULL) {
            raster_over(list, &view, &target);
        }
    }
}

static bool reset_chrome_atlas(void *context) {
    return app_chrome_reset_atlas((struct app_state *)context);
}

static uint32_t paint_title_chrome(void *context) {
    struct app_state *app = (struct app_state *)context;
    app_chrome_paint(app);
    return app->chrome.missing;
}

static uint32_t paint_bar_chrome(void *context) {
    struct app_state *app = (struct app_state *)context;
    app_chrome_paint_status(app);
    return app->chrome.bar_missing;
}

static void chrome(struct app_state *app, uint8_t *pixels) {
    struct app_status_chrome state = {
        &app->chrome.atlas,
        &app->chrome.list,
        app,
        reset_chrome_atlas,
        paint_title_chrome,
        paint_bar_chrome,
        pixels,
        app->size.buffer_width,
        app->size.buffer_height,
        app_title_pixels(app),
        app_status_pixels(app),
        app->disconnected,
        &app->chrome.bar_used_atlas,
        0,
        0,
    };
    app_status_draw_chrome(&state);
    app->chrome.missing = state.title_missing;
    app->chrome.bar_missing = state.bar_missing;
}

bool app_present(struct app_state *app, uint8_t *pixels) {
    app->again = false;
    if (!app->disconnected) {
        chrome(app, pixels);
    }
    if (!app->cpu && !content_vulkan(app, pixels)) {
        fprintf(stderr, "jui: Vulkan setup failed, falling back to CPU rasteriser\n");
        app->cpu = true;
    }
    if (app->cpu) {
        content_cpu(app, pixels);
    }
    if (app->disconnected) {
        chrome(app, pixels);
    }
    return true;
}

uint32_t app_render_stop(void) {
    uint32_t messages = 0;
    if (present.started) {
        struct vulkan_renderer_report report = vulkan_renderer_report();
        messages = report.validation_messages + report.faults;
        fprintf(stderr, "jui: Vulkan validation messages %u, renderer starts %u, resizes %u\n", messages, present.starts, present.resizes);
        vulkan_renderer_stop();
        present.started = false;
    }
    return messages;
}
