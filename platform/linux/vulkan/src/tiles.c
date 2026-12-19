#include <string.h>

#include "internal.h"
#include "platform/linux/vulkan/vulkan_renderer.h"

static bool tile_fits(const uint8_t *texels, int32_t stride, const struct render_area *area) {
    uint32_t size = vulkan.config.atlas_size;
    bool inside = area->left >= 0 && area->top >= 0 && area->width > 0 && area->height > 0 && (uint32_t)(area->left + area->width) <= size &&
                  (uint32_t)(area->top + area->height) <= size;
    bool room = vulkan.staging.mapped != NULL && vulkan.upload_count < vulkan_upload_limit;
    return inside && room && texels != NULL && stride >= area->width * vulkan_texel_bytes;
}

bool vulkan_renderer_tile(const uint8_t *texels, int32_t stride, const struct render_area *area) {
    if (!tile_fits(texels, stride, area)) {
        return false;
    }
    size_t size = vulkan.config.atlas_size;
    size_t row_bytes = (size_t)area->width * vulkan_texel_bytes;
    for (int32_t row = 0; row < area->height; row++) {
        size_t offset = ((size_t)(area->top + row) * size + (size_t)area->left) * vulkan_texel_bytes;
        memcpy((uint8_t *)vulkan.staging.mapped + offset, texels + (size_t)row * (size_t)stride, row_bytes);
    }
    VkBufferImageCopy copy = {
        .bufferOffset = ((VkDeviceSize)area->top * size + (VkDeviceSize)area->left) * vulkan_texel_bytes,
        .bufferRowLength = (uint32_t)size,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageOffset = {area->left, area->top, 0},
        .imageExtent = {(uint32_t)area->width, (uint32_t)area->height, 1},
    };
    vulkan.uploads[vulkan.upload_count] = copy;
    vulkan.upload_count++;
    return true;
}
