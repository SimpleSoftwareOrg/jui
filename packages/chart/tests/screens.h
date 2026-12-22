#ifndef CHART_TESTS_SCREENS_H
#define CHART_TESTS_SCREENS_H

#include <stdint.h>

#include "core/engine/engine.h"

enum {
    slot_root,
    slot_chart,
    slot_first_series,
    chart_slot = 1,
    view_width = 480,
    view_height = 260
};

void chart_numbers(JuiEngine *engine, const char *path, const int32_t *values, uint32_t count);
void chart_words(JuiEngine *engine, const char *path, const char *const *values, uint32_t count);
void chart_screen(JuiEngine *engine, uint32_t kind);
void chart_series_of(JuiEngine *engine, uint32_t count, const char *const *paths, const char *const *labels);

#endif
