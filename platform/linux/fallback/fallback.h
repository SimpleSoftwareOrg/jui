#ifndef JUI_PLATFORM_LINUX_FALLBACK_FALLBACK_H
#define JUI_PLATFORM_LINUX_FALLBACK_FALLBACK_H

#include <stdbool.h>
#include <stdint.h>

#include "text/font/font.h"

bool fallback_usable(const struct font_face *face, uint32_t codepoint);

#endif
