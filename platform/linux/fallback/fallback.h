#ifndef JUI_PLATFORM_LINUX_FALLBACK_FALLBACK_H
#define JUI_PLATFORM_LINUX_FALLBACK_FALLBACK_H

#include <stdbool.h>
#include <stdint.h>

#include "text/font/font.h"

enum { fallback_path_bytes = 4096 };

typedef struct {
    char path[fallback_path_bytes];
    int32_t index;
} FallbackMatch;

bool fallback_lookup(uint32_t codepoint, FallbackMatch *match);
bool fallback_usable(const struct font_face *face, uint32_t codepoint);

#endif
