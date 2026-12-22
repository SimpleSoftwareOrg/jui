#include "context.h"

#include <string.h>

enum { log_index_limit = 1048575 };

static const uint8_t no_bytes[] = "";

static const JuiLog *node_log(uint32_t node) {
    if (!context_node(node)) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t row = engine->frame.row[node];
    return jui_log_find(&engine->logs, jui_component_surface(&engine->tables, row), jui_component_slot_id(&engine->tables, row));
}

uint32_t sdk_log_count(SdkNode node) {
    const JuiLog *found = node_log(node);
    return found != 0 ? found->count : 0;
}

uint32_t sdk_log_dropped(SdkNode node) {
    const JuiLog *found = node_log(node);
    return found != 0 ? found->dropped : 0;
}

uint32_t sdk_log_line(SdkNode node, uint32_t index) {
    (void)node;
    uint32_t kept = index < log_index_limit ? index : log_index_limit;
    return sdk_ref_log | kept << sdk_option_index_shift;
}

JuiValue context_log_text(uint32_t node, uint32_t slot) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    JuiBytes line = jui_log_line(node_log(node), slot >> sdk_option_index_shift);
    value.type = jui_type_string;
    value.text.bytes = line.length > 0 ? line.bytes : no_bytes;
    value.text.length = line.length;
    return value;
}
