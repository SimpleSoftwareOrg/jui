#include <string.h>

#include "internal.h"
#include "platform/linux/vulkan/vulkan_renderer.h"

bool vulkan_area_fits(const struct render_area *area) {
    uint32_t size = vulkan.config.atlas_size;
    bool inside = area->left >= 0 && area->top >= 0 && area->width > 0 && area->height > 0;
    return inside && (uint32_t)area->width <= size && (uint32_t)area->height <= size && (uint32_t)area->left <= size - (uint32_t)area->width &&
           (uint32_t)area->top <= size - (uint32_t)area->height;
}

static bool stage_band(const uint8_t *texels, int32_t stride, const struct render_area *band) {
    size_t row_bytes = (size_t)band->width * vulkan_texel_bytes;
    VkDeviceSize bytes = (VkDeviceSize)row_bytes * (VkDeviceSize)band->height;
    bool full = vulkan.staging_used + bytes > vulkan_staging_bytes || vulkan.upload_count >= vulkan_upload_limit;
    if (full && !vulkan_flush_uploads()) {
        return false;
    }
    uint8_t *target = (uint8_t *)vulkan.staging.mapped + vulkan.staging_used;
    for (int32_t row = 0; row < band->height; row++) {
        memcpy(target + (size_t)row * row_bytes, texels + (size_t)row * (size_t)stride, row_bytes);
    }
    VkBufferImageCopy copy = {
        .bufferOffset = vulkan.staging_used,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageOffset = {band->left, band->top, 0},
        .imageExtent = {(uint32_t)band->width, (uint32_t)band->height, 1},
    };
    vulkan.uploads[vulkan.upload_count++] = copy;
    vulkan.staging_used += bytes;
    return true;
}

bool vulkan_renderer_tile(const uint8_t *texels, int32_t stride, const struct render_area *area) {
    if (vulkan.failed || texels == NULL || !vulkan_area_fits(area) || stride < area->width * vulkan_texel_bytes) {
        return false;
    }
    int32_t band_rows = (int32_t)(vulkan_staging_bytes / ((uint32_t)area->width * vulkan_texel_bytes));
    bool staged = band_rows > 0;
    for (int32_t top = 0; staged && top < area->height; top += band_rows) {
        struct render_area band = {area->left, area->top + top, area->width, area->height - top < band_rows ? area->height - top : band_rows};
        staged = stage_band(texels + (size_t)top * (size_t)stride, stride, &band);
    }
    return staged;
}

