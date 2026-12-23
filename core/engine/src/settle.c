#include "parts.h"

bool settle_user_input(uint32_t kind) {
    return kind == records_kind_pointer || kind == records_kind_key || kind == records_kind_text || kind == records_kind_a11y_action;
}

static bool picks_an_item(const RecordsHeader *header) {
    if (header->kind != records_kind_pointer) {
        return settle_user_input(header->kind);
    }
    const RecordsPointer *pointer = (const void *)header;
    return pointer->phase == records_pointer_down || pointer->phase == records_pointer_up;
}

bool settle_first(const JuiEngine *engine, const RecordsHeader *header) {
    return (engine->input_unsettled && settle_user_input(header->kind)) || (engine->data_unsettled && picks_an_item(header));
}
