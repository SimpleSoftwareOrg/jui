#include "theme/theme_ways.h"

const uint8_t jui_theme_ways[JUI_THEME_ID_COUNT][JUI_THEME_WAY_COUNT][JUI_THEME_WAY_STEPS] = {
    [JUI_THEME_ID_ANT] = {
        [JUI_THEME_WAY_COLOUR] = { 1, 3, 10, 22, 42, 75, 126, 180, 215, 236, 248, 254 },
        [JUI_THEME_WAY_OPENS] = { 1, 85, 152, 197, 223, 238, 247, 251, 254, 255 },
        [JUI_THEME_WAY_COVERS] = { 1, 107, 159, 188, 207, 219, 229, 235, 241, 245, 248, 250, 252, 253, 254, 255 },
        [JUI_THEME_WAY_MOVES] = { 1, 10, 28, 55, 86, 117, 145, 168, 187, 203, 216, 227, 235, 242, 247, 251, 254, 255 },
    },
    [JUI_THEME_ID_MATERIAL] = {
        [JUI_THEME_WAY_COLOUR] = { 1, 83, 156, 206, 233, 246, 252, 255 },
        [JUI_THEME_WAY_OPENS] = { 1, 83, 156, 206, 233, 246, 252, 255 },
        [JUI_THEME_WAY_COVERS] = { 1, 50, 101, 148, 186, 213, 230, 241, 248, 252, 254 },
        [JUI_THEME_WAY_MOVES] = { 1, 48, 96, 142, 180, 208, 226, 237, 244, 249, 252, 254, 255, 255 },
    },
    [JUI_THEME_ID_WORK] = {
        [JUI_THEME_WAY_COLOUR] = { 1, 7, 27, 75, 164, 224, 248 },
        [JUI_THEME_WAY_OPENS] = { 1, 132, 207, 238, 250, 254 },
        [JUI_THEME_WAY_COVERS] = { 1, 175, 219, 238, 248, 253, 255 },
        [JUI_THEME_WAY_MOVES] = { 1, 41, 117, 178, 216, 239, 251 },
    },
};
