#include "parts.h"

bool settle_user_input(uint32_t kind) {
    return kind == records_kind_pointer || kind == records_kind_key || kind == records_kind_text || kind == records_kind_a11y_action;
}

static uint32_t phase_of(const RecordsHeader *header) {
    const RecordsPointer *pointer = (const void *)header;
    return header->kind == records_kind_pointer ? pointer->phase : records_pointer_up;
}

bool settle_first(const JuiEngine *engine, const RecordsHeader *header) {
    uint32_t phase = phase_of(header);
    bool judged_as_shown = phase == records_pointer_down && engine->data_unsettled;
    bool picks_an_item = phase == records_pointer_up && engine->data_unsettled;
    bool stale_tree = header->kind != records_kind_pointer && engine->tree_unsettled;
    return settle_user_input(header->kind) && !judged_as_shown && (engine->input_unsettled || picks_an_item || stale_tree);
}
