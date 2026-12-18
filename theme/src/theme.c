#include "theme/theme.h"

#include <stddef.h>

extern const jui_theme_mode *const jui_theme_registry[];
extern const uint32_t jui_theme_registry_count;

static int matches(const jui_theme_mode *mode, uint32_t theme, uint32_t mode_id, uint32_t density) {
    return mode->theme == theme && mode->mode == mode_id && mode->density == density;
}

const jui_theme_mode *jui_theme_find(uint32_t theme, uint32_t mode, uint32_t density) {
    for (uint32_t position = 0; position < jui_theme_registry_count; position++) {
        if (matches(jui_theme_registry[position], theme, mode, density)) {
            return jui_theme_registry[position];
        }
    }
    return NULL;
}

uint32_t jui_theme_colour(const jui_theme_mode *mode, uint32_t slot) {
    if (mode == NULL || slot >= JUI_THEME_COLOUR_COUNT) {
        return 0;
    }
    return mode->colour[slot];
}

int32_t jui_theme_metric(const jui_theme_mode *mode, uint32_t slot) {
    if (mode == NULL || slot >= JUI_THEME_METRIC_COUNT) {
        return 0;
    }
    return mode->metric[slot];
}

const jui_theme_shadow *jui_theme_shadow_of(const jui_theme_mode *mode, uint32_t slot) {
    if (mode == NULL || slot >= JUI_THEME_SHADOW_COUNT) {
        return NULL;
    }
    return &mode->shadow[slot];
}
