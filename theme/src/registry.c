#include "theme/theme.h"

extern const jui_theme_mode jui_theme_ant_light_comfortable;
extern const jui_theme_mode jui_theme_ant_dark_comfortable;

const jui_theme_mode *const jui_theme_registry[] = {
    &jui_theme_ant_light_comfortable,
    &jui_theme_ant_dark_comfortable,
};

const uint32_t jui_theme_registry_count = 2;
