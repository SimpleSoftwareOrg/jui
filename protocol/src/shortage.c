#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

void shortage_open(Protocol *protocol) {
    protocol->shortage.surface = RECORDS_NONE;
}

bool shortage_tell(Protocol *protocol, uint32_t code) {
    RecordsError *record = outbox_start(&protocol->outbox, records_kind_error);
    if (record == NULL) {
        return false;
    }
    record->header.sequence = protocol->outbox.sequence;
    record->code = code;
    record->surface = protocol->shortage.surface;
    record->component = RECORDS_NONE;
    return outbox_finish(&protocol->outbox);
}

void shortage_begin(Protocol *protocol, uint32_t code, const char *text) {
    const ProtocolMessage *message = &protocol->message;
    bool short_of_room = text == limit_components || text == limit_properties || text == limit_component || text == limit_data || text == limit_message;
    if (!short_of_room || message->surface >= records_cap_surface || !protocol->surfaces.active[message->surface]) {
        return;
    }
    ProtocolShortage *shortage = &protocol->shortage;
    shortage->surface = message->surface;
    shortage->kind = message->kind;
    shortage->length = message->data_path_length;
    memcpy(shortage->path, message->data_path, message->data_path_length);
    if (shortage_tell(protocol, code)) {
        protocol->outbox.sequence++;
        outbox_commit(&protocol->outbox);
    }
}

static bool covers(const ProtocolText *outer, const ProtocolText *inner) {
    uint32_t length = outer->length;
    while (length > 0 && outer->bytes[length - 1] == '/') {
        length--;
    }
    bool starts = length <= inner->length && (length == 0 || memcmp(outer->bytes, inner->bytes, length) == 0);
    return starts && (length == 0 || length == inner->length || inner->bytes[length] == '/');
}

bool shortage_over(const Protocol *protocol) {
    const ProtocolShortage *shortage = &protocol->shortage;
    const ProtocolMessage *message = &protocol->message;
    if (shortage->surface == RECORDS_NONE || shortage->surface != message->surface || shortage->kind != message->kind) {
        return false;
    }
    ProtocolText refused = {shortage->path, shortage->length};
    ProtocolText given = {message->data_path, message->data_path_length};
    return covers(&given, &refused) || (message->has_window && covers(&refused, &given));
}
