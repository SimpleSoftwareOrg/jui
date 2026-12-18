#define _GNU_SOURCE 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "app.h"
#include "platform/linux/vulkan/vulkan_renderer.h"
#include "render/raster/raster.h"

static const char *const lavapipe_icds[] = {"/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "/usr/share/vulkan/icd.d/lvp_icd.json"};

static bool started;
static uint32_t started_width;
static uint32_t started_height;
static bool atlas_whole;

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

static bool start(const struct app_state *app) {
    struct vulkan_renderer_config config = {(uint32_t)app->size.buffer_width, (uint32_t)app->size.buffer_height, app_instance_capacity, app_atlas_side,
                                            getenv("JUI_VALIDATE") != NULL};
    if (started) {
        vulkan_renderer_stop();
    }
    started = vulkan_renderer_start(&config);
    started_width = config.width;
    started_height = config.height;
    atlas_whole = true;
    if (started) {
        struct vulkan_renderer_report report = vulkan_renderer_report();
        fprintf(stderr, "jui: Vulkan on %s, %ux%u\n", report.device_name, config.width, config.height);
    }
    return started;
}

static bool upload_atlas(struct app_state *app) {
    struct render_area dirty;
    bool changed = text_atlas_take_dirty(&app->atlas, &dirty);
    if (atlas_whole) {
        dirty = (struct render_area){0, 0, app_atlas_side, app_atlas_side};
        changed = true;
        atlas_whole = false;
    }
    struct render_atlas view = text_atlas_view(&app->atlas);
    return !changed || vulkan_renderer_atlas(&view, &dirty);
}

bool app_render_vulkan(struct app_state *app, uint8_t *pixels) {
    bool resized = !started || started_width != (uint32_t)app->size.buffer_width || started_height != (uint32_t)app->size.buffer_height;
    if (resized && !start(app)) {
        return false;
    }
    if (!upload_atlas(app) || !vulkan_renderer_draw(&app->list)) {
        return false;
    }
    memcpy(pixels, vulkan_renderer_pixels(), (size_t)app->size.buffer_width * (size_t)app->size.buffer_height * raster_pixel_bytes);
    return true;
}

void app_render_cpu(struct app_state *app, uint8_t *pixels) {
    struct render_atlas view = text_atlas_view(&app->atlas);
    struct raster_rows rows = {pixels, (uint32_t)app->size.buffer_width, 0, (uint32_t)app->size.buffer_height};
    raster_rows(&app->list, &view, &rows);
}

uint32_t app_render_stop(void) {
    uint32_t messages = 0;
    if (started) {
        struct vulkan_renderer_report report = vulkan_renderer_report();
        messages = report.validation_messages + report.faults;
        fprintf(stderr, "jui: Vulkan validation messages %u\n", report.validation_messages);
        vulkan_renderer_stop();
        started = false;
    }
    return messages;
}
