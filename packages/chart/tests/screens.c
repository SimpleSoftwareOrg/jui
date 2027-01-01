#include "screens.h"

#include <stdio.h>

#include "kit.h"
#include "packages/chart/chart.h"
#include "packages/chart/src/parts.h"

static const char chart_id[] = "io.github.simplesoftwareorg.jui.chart.v1";

void chart_numbers(JuiEngine *engine, const char *path, const int32_t *values, uint32_t count) {
    char item[64];
    kit_data_container(engine, path, records_value_array);
    for (uint32_t index = 0; index < count; index++) {
        snprintf(item, sizeof item, "%s/%u", path, index);
        kit_data_number(engine, item, values[index]);
    }
}

void chart_words(JuiEngine *engine, const char *path, const char *const *values, uint32_t count) {
    char item[64];
    kit_data_container(engine, path, records_value_array);
    for (uint32_t index = 0; index < count; index++) {
        snprintf(item, sizeof item, "%s/%u", path, index);
        kit_data_text(engine, item, values[index]);
    }
}

void chart_screen(JuiEngine *engine, uint32_t kind) {
    static const uint32_t root[] = {slot_chart};
    jui_engine_init(engine);
    kit_create(engine);
    kit_viewport(engine, view_width, view_height);
    kit_catalog(engine, chart_slot, chart_id, chart_catalog_hash);
    kit_component(engine, slot_root, "root", "Column");
    kit_children(engine, slot_root, root, 1);
    kit_typed(engine, slot_chart, chart_slot, kind);
    (void)jui_engine_register(engine, chart_package());
}

void chart_series_of(JuiEngine *engine, uint32_t count, const char *const *paths, const char *const *labels) {
    uint32_t children[4];
    for (uint32_t index = 0; index < count; index++) {
        children[index] = slot_first_series + index;
        kit_typed(engine, children[index], chart_slot, chart_series);
        kit_slot_bound(engine, children[index], chart_series_values, paths[index]);
        kit_slot_text(engine, children[index], chart_series_label, labels[index]);
    }
    kit_children(engine, slot_chart, children, count);
}
