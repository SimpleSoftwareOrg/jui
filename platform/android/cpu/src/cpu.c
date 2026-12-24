#include "platform/android/cpu/cpu.h"
#include "text/atlas/atlas.h"

static uint8_t texels[(size_t)cpu_atlas_side * cpu_atlas_side * text_atlas_texel_bytes];

uint8_t *cpu_texels(void) {
    return texels;
}
