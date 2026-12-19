#include <string.h>

#include "internal.h"
#include "platform/native/driver/driver.h"
#include "render/raster/raster.h"

enum present_constants { window_format_rgba = 1 };

struct present_state {
    ANativeWindow *window;
    uint32_t width;
    uint32_t height;
    uint32_t epoch;
    bool vulkan;
};

static struct present_state present;

static void use_vulkan(uint32_t width, uint32_t height, const struct render_atlas *atlas) {
    bool wanted = !android_property_on("debug.jui.raster");
    bool before = present.vulkan;
    if (before && wanted && present.width == width && present.height == height) {
        return;
    }
    if (before) {
        android_vulkan_stop();
    }
    present.vulkan = wanted && android_vulkan_start(width, height, atlas);
    present.epoch += present.vulkan || before ? 1u : 0u;
    android_note(present.vulkan ? "frames through vulkan" : "frames through the cpu rasteriser", width, height);
}

bool present_attach(ANativeWindow *window, uint32_t width, uint32_t height, const struct render_atlas *atlas) {
    if (ANativeWindow_setBuffersGeometry(window, (int32_t)width, (int32_t)height, window_format_rgba) != 0) {
        return false;
    }
    use_vulkan(width, height, atlas);
    present.window = window;
    present.width = width;
    present.height = height;
    return true;
}

bool present_vulkan(void) {
    return present.vulkan;
}

uint32_t present_epoch(void) {
    return present.epoch;
}

void present_release(void) {
    present.window = NULL;
}

static bool placed(const ANativeWindow_Buffer *buffer, const struct render_list *list, const struct android_origin *origin) {
    return origin->left + list->surface.width <= (uint32_t)buffer->width && origin->top + list->surface.height <= (uint32_t)buffer->height;
}

static uint8_t *pixel_at(const ANativeWindow_Buffer *buffer, uint32_t across, uint32_t down) {
    uint8_t *bits = buffer->bits;
    return bits + ((size_t)down * (size_t)buffer->stride + across) * raster_pixel_bytes;
}

static void raster_part(const ANativeWindow_Buffer *buffer, const struct render_list *list, const struct render_atlas *atlas,
                        const struct android_origin *origin) {
    uint32_t stride = (uint32_t)buffer->stride;
    for (uint32_t first = 0; first < list->surface.height; first += raster_strip_rows) {
        uint32_t count = list->surface.height - first < raster_strip_rows ? list->surface.height - first : raster_strip_rows;
        struct raster_rows rows = {pixel_at(buffer, origin->left, origin->top + first), stride, first, count};
        if (list->first == 0) {
            raster_rows(list, atlas, &rows);
        } else {
            raster_over(list, atlas, &rows);
        }
    }
}

static void raster_into(const ANativeWindow_Buffer *buffer, const struct render_list *list, const struct render_atlas *atlas,
                        const struct android_origin *origin) {
    raster_part(buffer, list, atlas, origin);
    uint32_t parts = driver_parts();
    for (uint32_t index = 1; index < parts && list != NULL; index++) {
        list = driver_part(index);
        if (list != NULL) {
            raster_part(buffer, list, atlas, origin);
        }
    }
}

static struct render_list framed(const struct render_list *list) {
    struct render_list sized = *list;
    sized.surface.width = present.width;
    sized.surface.height = present.height;
    return sized;
}

bool present_part(const struct render_list *list) {
    struct render_list sized = framed(list);
    return present.vulkan && android_vulkan_part(&sized);
}

static bool copy_into(const ANativeWindow_Buffer *buffer, const struct render_list *list, const struct android_origin *origin) {
    struct render_list sized = framed(list);
    if (!android_vulkan_draw(&sized)) {
        return false;
    }
    const uint8_t *pixels = android_vulkan_pixels();
    size_t source_row = (size_t)present.width * raster_pixel_bytes;
    for (uint32_t row = 0; row < list->surface.height; row++) {
        memcpy(pixel_at(buffer, origin->left, origin->top + row), pixels + row * source_row, (size_t)list->surface.width * raster_pixel_bytes);
    }
    return true;
}

static void fill_row(const ANativeWindow_Buffer *buffer, uint32_t down, uint32_t first, uint32_t last, const uint8_t *colour) {
    for (uint32_t across = first; across < last; across++) {
        memcpy(pixel_at(buffer, across, down), colour, raster_pixel_bytes);
    }
}

static void fill_margins(const ANativeWindow_Buffer *buffer, const struct render_list *list, const struct android_origin *origin) {
    uint8_t colour[raster_pixel_bytes];
    memcpy(colour, pixel_at(buffer, origin->left, origin->top), sizeof colour);
    uint32_t right = origin->left + list->surface.width;
    uint32_t bottom = origin->top + list->surface.height;
    for (uint32_t down = 0; down < (uint32_t)buffer->height; down++) {
        bool inside = down >= origin->top && down < bottom;
        fill_row(buffer, down, 0, inside ? origin->left : (uint32_t)buffer->width, colour);
        if (inside) {
            fill_row(buffer, down, right, (uint32_t)buffer->width, colour);
        }
    }
}

void present_atlas(const struct render_atlas *atlas, const struct render_area *dirty) {
    if (present.vulkan && !android_vulkan_atlas(atlas, dirty)) {
        android_note("atlas upload failed", dirty->width, dirty->height);
    }
}

bool present_tile(const struct text_atlas_upload *tile) {
    return present.vulkan && android_vulkan_tile(tile);
}

bool present_frame(const struct render_list *list, const struct render_atlas *atlas, const struct android_origin *origin) {
    ANativeWindow_Buffer buffer;
    if (present.window == NULL || ANativeWindow_lock(present.window, &buffer, NULL) != 0) {
        return false;
    }
    bool drawn = placed(&buffer, list, origin) && list->surface.width > 0 && list->surface.height > 0;
    if (drawn && present.vulkan) {
        drawn = copy_into(&buffer, list, origin);
    } else if (drawn) {
        raster_into(&buffer, list, atlas, origin);
    }
    if (drawn) {
        fill_margins(&buffer, list, origin);
    }
    return ANativeWindow_unlockAndPost(present.window) == 0 && drawn;
}

void present_stop(void) {
    if (present.vulkan) {
        android_vulkan_stop();
    }
    present = (struct present_state){0};
}
