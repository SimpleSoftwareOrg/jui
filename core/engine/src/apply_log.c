#include "parts.h"

static void log_place_forget(JuiEngine *engine, const RecordsLogAppend *record) {
    uint32_t row = jui_component_row(&engine->tables, record->component);
    if ((record->flags & records_log_clear) != 0 && jui_component_surface(&engine->tables, row) == record->surface) {
        jui_component_set_state(&engine->tables, row, 0);
    }
}

JuiApplyStatus apply_log(JuiEngine *engine, const RecordsLogAppend *record) {
    if (!jui_surface_live(&engine->tables, record->surface)) {
        return jui_apply_integrity;
    }
    JuiLogStatus status = jui_log_append(&engine->logs, record);
    if (status == jui_log_full) {
        return jui_apply_full;
    }
    if (status == jui_log_ok) {
        log_place_forget(engine, record);
    }
    return status == jui_log_ok ? jui_apply_ok : jui_apply_malformed;
}
