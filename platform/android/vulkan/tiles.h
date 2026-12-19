#ifndef JUI_PLATFORM_ANDROID_VULKAN_TILES_H
#define JUI_PLATFORM_ANDROID_VULKAN_TILES_H

#include <stdbool.h>
#include <stdint.h>

#include "render/render.h"

bool vulkan_tile(const uint8_t *texels, int32_t stride, const struct render_area *area);

#endif
