#ifndef JUI_THEME_THEME_WAYS_H
#define JUI_THEME_THEME_WAYS_H

#include <stdint.h>

#include "theme/theme_axes.h"

enum {
    JUI_THEME_WAY_COLOUR = 0,
    JUI_THEME_WAY_OPENS,
    JUI_THEME_WAY_COVERS,
    JUI_THEME_WAY_MOVES,
    JUI_THEME_WAY_COUNT
};

enum { JUI_THEME_WAY_STEPS = 18 };

extern const uint8_t jui_theme_ways[JUI_THEME_ID_COUNT][JUI_THEME_WAY_COUNT][JUI_THEME_WAY_STEPS];

#endif
