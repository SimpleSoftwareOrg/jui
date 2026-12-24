#ifndef JUI_PLATFORM_ANDROID_CPU_CPU_H
#define JUI_PLATFORM_ANDROID_CPU_CPU_H

#include <stdint.h>

enum cpu_atlas { cpu_atlas_side = 256 };

uint8_t *cpu_texels(void);

#endif
