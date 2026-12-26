#include "theme/theme.h"

extern const jui_theme_palette jui_theme_ant_palettes[JUI_THEME_PALETTE_COUNT];
extern const jui_theme_metrics jui_theme_ant_metrics[JUI_THEME_METRICS_COUNT];
extern const jui_theme_palette jui_theme_material_palettes[JUI_THEME_PALETTE_COUNT];
extern const jui_theme_metrics jui_theme_material_metrics[JUI_THEME_METRICS_COUNT];
extern const jui_theme_palette jui_theme_work_palettes[JUI_THEME_PALETTE_COUNT];
extern const jui_theme_metrics jui_theme_work_metrics[JUI_THEME_METRICS_COUNT];

const jui_theme_palette *const jui_theme_palette_table[JUI_THEME_ID_COUNT] = {
    jui_theme_ant_palettes,
    jui_theme_material_palettes,
    jui_theme_work_palettes,
};

const jui_theme_metrics *const jui_theme_metrics_table[JUI_THEME_ID_COUNT] = {
    jui_theme_ant_metrics,
    jui_theme_material_metrics,
    jui_theme_work_metrics,
};

const int16_t jui_theme_ease_table[JUI_THEME_ID_COUNT][JUI_THEME_MOTION_EASE_COUNT] = {
    { 645, 45, 355, 1000 },
    { 200, 0, 0, 1000 },
    { 645, 45, 355, 1000 },
};

const uint16_t jui_theme_scale_percent[JUI_THEME_SCALE_COUNT] = { 100, 150, 200 };
