#include "parts.h"

#include <string.h>

static uint32_t node_of_row(const JuiFrame *frame, uint32_t row) {
    uint32_t found = sdk_node_none;
    for (uint32_t node = frame->nodes; node > 0 && row != jui_row_none; node--) {
        found = frame->row[node - 1] == row ? node - 1 : found;
    }
    return found;
}

JuiApplyStatus route_arrived(JuiEngine *engine, const RecordsRoute *record) {
    const uint8_t *bytes = jui_span_bytes(&record->header, record->route).bytes;
    uint32_t node = node_of_row(&engine->frame, engine->calls.route.row);
    if (record->route.length > jui_scratch_bytes) {
        return jui_apply_full;
    }
    if (node == sdk_node_none) {
        return jui_apply_ok;
    }
    jui_frame_enter(engine);
    if (record->route.length > 0) {
        memcpy(engine->frame.reads.scratch, bytes, record->route.length);
    }
    engine->frame.reads.scratch_used = record->route.length;
    uint32_t used = parts_event(engine, node, sdk_event_route, 0);
    (void)used;
    return jui_apply_ok;
}
