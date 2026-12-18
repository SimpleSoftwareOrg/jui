#ifndef JUI_TOOLS_SCENARIO_FONTS_FONTS_H
#define JUI_TOOLS_SCENARIO_FONTS_FONTS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/replay/replay.h"
#include "theme/theme_axes.h"

bool scenario_fonts_load(void);
void scenario_fonts_note(JuiReplay *replay, uint32_t theme);

#endif
