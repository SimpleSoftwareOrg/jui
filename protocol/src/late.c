#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static uint32_t resolve_call(Protocol *protocol, uint32_t call, uint8_t *blob) {
    const RecordsOp *ops = protocol->program.ops;
    uint32_t start = op_subtree_start(ops, call - 1);
    uint32_t count = call - start;
    memcpy(protocol->scratch, ops + start, count * sizeof(RecordsOp));
    ProtocolText name = op_text(protocol, call);
    RecordsOp resolved = ops[call];
    uint32_t code = function_resolve(protocol, &name, count, &resolved);
    uint8_t *entry = blob + records_program_header_bytes + call * records_size_op;
    memcpy(entry + offsetof(RecordsOp, count), &resolved.count, sizeof resolved.count);
    memcpy(entry + offsetof(RecordsOp, index), &resolved.index, sizeof resolved.index);
    return code;
}

static uint32_t late_program(Protocol *protocol, uint8_t *blob, uint32_t length) {
    if (!program_load(protocol, blob, length)) {
        return 0;
    }
    uint32_t code = 0;
    for (uint32_t i = 1; i < protocol->program.op_count && code == 0; i++) {
        const RecordsOp *entry = &protocol->program.ops[i];
        bool unresolved = entry->code == records_op_call && entry->count == RECORDS_NO_CATALOG;
        code = unresolved ? resolve_call(protocol, i, blob) : 0;
    }
    return code;
}

static uint32_t late_record(Protocol *protocol, uint32_t place, uint32_t component) {
    RecordsProperty property;
    memcpy(&property, outbox_view(&protocol->outbox) + place, sizeof property);
    if (property.value != records_value_program) {
        return 0;
    }
    ProtocolPlace where = {component, {NULL, 0}, record_key_text(protocol, place), RECORDS_NONE};
    place_path(protocol, &where);
    return late_program(protocol, outbox_bytes(&protocol->outbox) + place + property.text.offset, property.text.length);
}

static uint32_t late_records(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t components = 0;
    for (uint32_t place = protocol->message.start; place < outbox->used; place += outbox_record_length(outbox, place)) {
        uint32_t kind = outbox_record_kind(outbox, place);
        components += kind == records_kind_component ? 1 : 0;
        uint32_t code = kind == records_kind_property && components > 0 ? late_record(protocol, place, components - 1) : 0;
        if (code != 0) {
            return code;
        }
    }
    return 0;
}

__attribute__((minsize)) uint32_t late_calls(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    if (!message->late_catalog || protocol->catalogs.configured_count == 0) {
        return 0;
    }
    message->late_place = true;
    uint32_t code = late_records(protocol);
    message->late_place = false;
    return code;
}
