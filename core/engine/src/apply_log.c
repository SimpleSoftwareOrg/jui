#include "parts.h"

static void log_changed(JuiEngine *engine, const RecordsLogAppend *record) {
    uint32_t row = jui_component_row(&engine->tables, record->component);
    if (jui_component_surface(&engine->tables, row) != record->surface) {
        return;
    }
    if ((record->flags & records_log_clear) != 0) {
        jui_component_set_state(&engine->tables, row, 0);
        jui_frame_row_states_forget(engine, row);
    }
    jui_component_touch(&engine->tables, row);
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
        log_changed(engine, record);
    }
    return status == jui_log_ok ? jui_apply_ok : jui_apply_malformed;
}
