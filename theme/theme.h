#ifndef JUI_THEME_THEME_H
#define JUI_THEME_THEME_H

#include <stdint.h>

#include "theme/theme_slots.h"

enum {
    JUI_THEME_ID_ANT = 0,
    JUI_THEME_ID_COUNT
};

enum {
    JUI_THEME_MODE_LIGHT = 0,
    JUI_THEME_MODE_DARK,
    JUI_THEME_MODE_COUNT
};

enum {
    JUI_THEME_DENSITY_TOUCH = 0,
    JUI_THEME_DENSITY_COMFORTABLE,
    JUI_THEME_DENSITY_COMPACT,
    JUI_THEME_DENSITY_COUNT
};

enum {
    JUI_THEME_SHADOW_LAYER_COUNT = 3
};

typedef struct {
    int16_t offset_x;
    int16_t offset_y;
    int16_t blur;
    int16_t spread;
    uint32_t colour;
} jui_theme_shadow_layer;

typedef struct {
    jui_theme_shadow_layer layer[JUI_THEME_SHADOW_LAYER_COUNT];
} jui_theme_shadow;

typedef struct {
    uint8_t theme;
    uint8_t mode;
    uint8_t density;
    uint32_t colour[JUI_THEME_COLOUR_COUNT];
    int16_t metric[JUI_THEME_METRIC_COUNT];
    jui_theme_shadow shadow[JUI_THEME_SHADOW_COUNT];
} jui_theme_mode;

const jui_theme_mode *jui_theme_find(uint32_t theme, uint32_t mode, uint32_t density);
uint32_t jui_theme_colour(const jui_theme_mode *mode, uint32_t slot);
int32_t jui_theme_metric(const jui_theme_mode *mode, uint32_t slot);
const jui_theme_shadow *jui_theme_shadow_of(const jui_theme_mode *mode, uint32_t slot);

#endif
