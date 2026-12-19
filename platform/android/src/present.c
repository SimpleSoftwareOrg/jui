#include <string.h>

#include "internal.h"
#include "render/raster/raster.h"

enum present_constants { window_format_rgba = 1 };

struct present_state {
    ANativeWindow *window;
    uint32_t width;
    uint32_t height;
    bool vulkan;
};

static struct present_state present;

static bool use_vulkan(uint32_t width, uint32_t height) {
    if (android_property_on("debug.jui.raster")) {
        return false;
    }
    if (present.vulkan && present.width == width && present.height == height) {
        return true;
    }
    if (present.vulkan) {
        android_vulkan_stop();
    }
    present.vulkan = android_vulkan_start(width, height, android_atlas_view());
    android_note(present.vulkan ? "frames through vulkan" : "frames through the cpu rasteriser", width, height);
    return present.vulkan;
}

bool present_attach(ANativeWindow *window, uint32_t width, uint32_t height) {
    if (ANativeWindow_setBuffersGeometry(window, (int32_t)width, (int32_t)height, window_format_rgba) != 0) {
        return false;
    }
    (void)use_vulkan(width, height);
    present.window = window;
    present.width = width;
    present.height = height;
    return true;
}

void present_release(void) {
    present.window = NULL;
}

static void raster_into(const ANativeWindow_Buffer *buffer, const struct render_list *list, const struct render_atlas *atlas) {
    uint8_t *bits = buffer->bits;
    uint32_t stride = (uint32_t)buffer->stride;
    uint32_t height = (uint32_t)buffer->height < list->surface.height ? (uint32_t)buffer->height : list->surface.height;
    for (uint32_t first = 0; first < height; first += raster_strip_rows) {
        uint32_t count = height - first < raster_strip_rows ? height - first : raster_strip_rows;
        struct raster_rows rows = {bits + (size_t)first * stride * raster_pixel_bytes, stride, first, count};
        raster_rows(list, atlas, &rows);
    }
}

static bool copy_into(const ANativeWindow_Buffer *buffer, const struct render_list *list) {
    if (!android_vulkan_draw(list)) {
        return false;
    }
    const uint8_t *pixels = android_vulkan_pixels();
    uint8_t *bits = buffer->bits;
    uint32_t width = (uint32_t)buffer->width < list->surface.width ? (uint32_t)buffer->width : list->surface.width;
    uint32_t height = (uint32_t)buffer->height < list->surface.height ? (uint32_t)buffer->height : list->surface.height;
    size_t source_row = (size_t)list->surface.width * raster_pixel_bytes;
    size_t target_row = (size_t)buffer->stride * raster_pixel_bytes;
    for (uint32_t row = 0; row < height; row++) {
        memcpy(bits + row * target_row, pixels + row * source_row, (size_t)width * raster_pixel_bytes);
    }
    return true;
}

void present_atlas(const struct render_atlas *atlas, const struct render_area *dirty) {
    if (present.vulkan && !android_vulkan_atlas(atlas, dirty)) {
        android_note("atlas upload failed", dirty->width, dirty->height);
    }
}

bool present_frame(const struct render_list *list, const struct render_atlas *atlas) {
    ANativeWindow_Buffer buffer;
    if (present.window == NULL || ANativeWindow_lock(present.window, &buffer, NULL) != 0) {
        return false;
    }
    bool drawn = true;
    if (present.vulkan && !android_property_on("debug.jui.raster")) {
        drawn = copy_into(&buffer, list);
    } else {
        raster_into(&buffer, list, atlas);
    }
    return ANativeWindow_unlockAndPost(present.window) == 0 && drawn;
}

void present_stop(void) {
    if (present.vulkan) {
        android_vulkan_stop();
    }
    present = (struct present_state){0};
}
