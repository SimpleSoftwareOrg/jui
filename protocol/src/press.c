#include <string.h>

#include "protocol/src/internal.h"

void protocol_press_session(Protocol *protocol, uint64_t number) {
    protocol->press.session = number;
    protocol->press.numbered = true;
}

bool page_gone(const Protocol *protocol, uint32_t surface, uint32_t seen) {
    uint32_t now = protocol->outbox.sequence;
    return surface < records_cap_surface && now - seen > now - protocol->surfaces.emptied_at[surface];
}

static bool action_lost(Protocol *protocol, const uint8_t *record) {
    RecordsAction action;
    memcpy(&action, record, sizeof action);
    if (!page_gone(protocol, action.surface, action.seen)) {
        return false;
    }
    protocol->press.lost = true;
    protocol->action_metadata.held = false;
    return true;
}

static bool error_late(const Protocol *protocol, const uint8_t *record) {
    RecordsError error;
    memcpy(&error, record, sizeof error);
    return page_gone(protocol, error.surface, error.header.cause);
}

bool record_late(Protocol *protocol, const uint8_t *record, uint32_t kind) {
    if (kind == records_kind_action) {
        return action_lost(protocol, record);
    }
    return kind == records_kind_error && error_late(protocol, record);
}

void press_tell(Protocol *protocol) {
    protocol->press.lost = protocol->press.lost && !protocol_act_lost(protocol);
}
