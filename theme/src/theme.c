#include "theme/theme.h"

#include <stddef.h>

extern const jui_theme_palette *const jui_theme_palette_table[JUI_THEME_ID_COUNT];
extern const jui_theme_metrics *const jui_theme_metrics_table[JUI_THEME_ID_COUNT];
extern const int16_t jui_theme_ease_table[JUI_THEME_ID_COUNT][JUI_THEME_MOTION_EASE_COUNT];
extern const uint16_t jui_theme_scale_percent[JUI_THEME_SCALE_COUNT];

static uint32_t distance(uint32_t first, uint32_t second) {
    return first > second ? first - second : second - first;
}

static uint8_t nearest_scale_step(uint32_t percent) {
    uint8_t best = 0;
    for (uint8_t step = 1; step < JUI_THEME_SCALE_COUNT; step++) {
        if (distance(jui_theme_scale_percent[step], percent) <= distance(jui_theme_scale_percent[best], percent)) {
            best = step;
        }
    }
    return best;
}

static int32_t request_is_known(const jui_theme_request *request) {
    return request != NULL && request->theme < JUI_THEME_ID_COUNT && request->mode < JUI_THEME_MODE_COUNT && request->density < JUI_THEME_DENSITY_COUNT;
}

static uint32_t palette_index(const jui_theme_request *request, uint32_t contrast) {
    return request->mode * JUI_THEME_CONTRAST_COUNT + contrast;
}

static uint32_t metrics_index(const jui_theme_request *request, uint32_t scale_step) {
    return request->density * JUI_THEME_SCALE_COUNT + scale_step;
}

int32_t jui_theme_select(const jui_theme_request *request, jui_theme_mode *selected) {
    if (selected == NULL || !request_is_known(request)) {
        return 0;
    }
    selected->theme = request->theme;
    selected->mode = request->mode;
    selected->density = request->density;
    selected->contrast = request->high_contrast ? JUI_THEME_CONTRAST_HIGH : JUI_THEME_CONTRAST_NORMAL;
    selected->motion = request->reduced_motion ? JUI_THEME_MOTION_REDUCED : JUI_THEME_MOTION_FULL;
    selected->scale_step = nearest_scale_step(request->text_scale_percent);
    selected->palette = &jui_theme_palette_table[request->theme][palette_index(request, selected->contrast)];
    selected->metrics = &jui_theme_metrics_table[request->theme][metrics_index(request, selected->scale_step)];
    return 1;
}

uint32_t jui_theme_scale_percent_of(const jui_theme_mode *mode) {
    if (mode == NULL || mode->scale_step >= JUI_THEME_SCALE_COUNT) {
        return JUI_THEME_SCALE_PERCENT_MIN;
    }
    return jui_theme_scale_percent[mode->scale_step];
}

uint32_t jui_theme_colour(const jui_theme_mode *mode, uint32_t slot) {
    if (mode == NULL || mode->palette == NULL || slot >= JUI_THEME_COLOUR_COUNT) {
        return 0;
    }
    return mode->palette->colour[slot];
}

static int32_t ease_metric(const jui_theme_mode *mode, uint32_t slot) {
    if (mode->theme >= JUI_THEME_ID_COUNT) {
        return 0;
    }
    return jui_theme_ease_table[mode->theme][slot - JUI_THEME_METRIC_MOTION_EASE_X1];
}

static int32_t stored_metric(const jui_theme_mode *mode, uint32_t slot) {
    if (slot == JUI_THEME_METRIC_MOTION_DURATION_MID && mode->motion == JUI_THEME_MOTION_REDUCED) {
        return 0;
    }
    if (slot >= JUI_THEME_METRIC_MOTION_EASE_X1 && slot <= JUI_THEME_METRIC_MOTION_EASE_Y2) {
        return ease_metric(mode, slot);
    }
    uint32_t index = slot > JUI_THEME_METRIC_MOTION_EASE_Y2 ? slot - JUI_THEME_MOTION_EASE_COUNT : slot;
    return mode->metrics->metric[index];
}

int32_t jui_theme_metric(const jui_theme_mode *mode, uint32_t slot) {
    if (mode == NULL || mode->metrics == NULL || slot >= JUI_THEME_METRIC_COUNT) {
        return 0;
    }
    return stored_metric(mode, slot);
}

const jui_theme_shadow *jui_theme_shadow_of(const jui_theme_mode *mode, uint32_t slot) {
    if (mode == NULL || mode->palette == NULL || slot >= JUI_THEME_SHADOW_COUNT) {
        return NULL;
    }
    return &mode->palette->shadow[slot];
}
