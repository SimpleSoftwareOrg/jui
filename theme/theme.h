#ifndef JUI_THEME_THEME_H
#define JUI_THEME_THEME_H

#include <stdint.h>

#include "theme/theme_axes.h"
#include "theme/theme_slots.h"

enum {
    JUI_THEME_SHADOW_LAYER_COUNT = 3,
    JUI_THEME_SCALE_PERCENT_MIN = 100,
    JUI_THEME_MOTION_EASE_COUNT = JUI_THEME_METRIC_MOTION_EASE_Y2 - JUI_THEME_METRIC_MOTION_EASE_X1 + 1,
    JUI_THEME_METRIC_ROW_COUNT = JUI_THEME_METRIC_COUNT - JUI_THEME_MOTION_EASE_COUNT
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
    uint32_t colour[JUI_THEME_COLOUR_COUNT];
    jui_theme_shadow shadow[JUI_THEME_SHADOW_COUNT];
} jui_theme_palette;

typedef struct {
    uint8_t metric[JUI_THEME_METRIC_ROW_COUNT];
} jui_theme_metrics;

typedef struct {
    uint8_t theme;
    uint8_t mode;
    uint8_t density;
    uint8_t contrast;
    uint8_t motion;
    uint8_t scale_step;
    const jui_theme_palette *palette;
    const jui_theme_metrics *metrics;
} jui_theme_mode;

typedef struct {
    uint8_t theme;
    uint8_t mode;
    uint8_t density;
    uint8_t high_contrast;
    uint8_t reduced_motion;
    uint16_t text_scale_percent;
} jui_theme_request;

__attribute__((warn_unused_result)) int32_t jui_theme_select(const jui_theme_request *request, jui_theme_mode *selected);
__attribute__((warn_unused_result)) uint32_t jui_theme_scale_percent_of(const jui_theme_mode *mode);
__attribute__((warn_unused_result)) uint32_t jui_theme_colour(const jui_theme_mode *mode, uint32_t slot);
__attribute__((warn_unused_result)) int32_t jui_theme_metric(const jui_theme_mode *mode, uint32_t slot);
__attribute__((warn_unused_result)) const jui_theme_shadow *jui_theme_shadow_of(const jui_theme_mode *mode, uint32_t slot);

#endif
