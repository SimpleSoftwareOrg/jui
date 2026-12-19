#include "platform/android/cpu/cpu.h"
#include "platform/android/driver/driver.h"

static uint8_t texels[(size_t)driver_atlas_side * driver_atlas_side * text_atlas_texel_bytes];

uint8_t *cpu_texels(void) {
    return texels;
}
