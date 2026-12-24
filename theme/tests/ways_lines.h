#ifndef JUI_THEME_TESTS_WAYS_LINES_H
#define JUI_THEME_TESTS_WAYS_LINES_H

#include "theme/theme_ways.h"

typedef struct {
    uint32_t theme;
    uint32_t kind;
    uint32_t length;
    uint32_t curve[4];
} JuiThemeWayLine;

static const JuiThemeWayLine jui_theme_way_lines[] = {
    { JUI_THEME_ID_ANT, JUI_THEME_WAY_COLOUR, 200, { 645, 45, 355, 1000 } },
    { JUI_THEME_ID_ANT, JUI_THEME_WAY_OPENS, 200, { 230, 1000, 320, 1000 } },
    { JUI_THEME_ID_ANT, JUI_THEME_WAY_COVERS, 300, { 80, 820, 170, 1000 } },
    { JUI_THEME_ID_ANT, JUI_THEME_WAY_MOVES, 300, { 250, 100, 250, 1000 } },
    { JUI_THEME_ID_MATERIAL, JUI_THEME_WAY_COLOUR, 150, { 310, 940, 340, 1000 } },
    { JUI_THEME_ID_MATERIAL, JUI_THEME_WAY_OPENS, 150, { 310, 940, 340, 1000 } },
    { JUI_THEME_ID_MATERIAL, JUI_THEME_WAY_COVERS, 200, { 340, 800, 340, 1000 } },
    { JUI_THEME_ID_MATERIAL, JUI_THEME_WAY_MOVES, 350, { 270, 1060, 180, 1000 } },
};

#endif
