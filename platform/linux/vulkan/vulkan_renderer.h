#ifndef JUI_PLATFORM_LINUX_VULKAN_RENDERER_H
#define JUI_PLATFORM_LINUX_VULKAN_RENDERER_H

#include <stdbool.h>
#include <stdint.h>

#include "render/render.h"

struct vulkan_renderer_config {
    uint32_t width;
    uint32_t height;
    uint32_t instance_capacity;
    uint32_t atlas_size;
    bool validate;
    bool hardware;
};

struct vulkan_renderer_report {
    uint32_t validation_messages;
    uint32_t faults;
    uint64_t device_bytes;
    char device_name[256];
};

bool vulkan_renderer_start(const struct vulkan_renderer_config *config);
bool vulkan_renderer_atlas(const struct render_atlas *atlas, const struct render_area *texels);
bool vulkan_renderer_tile(const uint8_t *texels, int32_t stride, const struct render_area *area);
bool vulkan_renderer_resize(uint32_t width, uint32_t height);
bool vulkan_renderer_part(const struct render_list *list);
bool vulkan_renderer_draw(const struct render_list *list);
const uint8_t *vulkan_renderer_pixels(void);
struct vulkan_renderer_report vulkan_renderer_report(void);
void vulkan_renderer_stop(void);

#endif
