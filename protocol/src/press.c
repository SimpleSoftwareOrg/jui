#include <string.h>

#include "protocol/src/internal.h"

void protocol_press_session(Protocol *protocol, uint64_t number) {
    protocol->press.session = number;
    protocol->press.numbered = true;
}

typedef struct {
    uint32_t surface;
    uint32_t seen;
    bool person;
} Origin;

static Origin action_origin(const uint8_t *record) {
    RecordsAction action;
    memcpy(&action, record, sizeof action);
    return (Origin){action.surface, action.seen, true};
}

static Origin call_origin(const uint8_t *record) {
    RecordsAgentCall call;
    memcpy(&call, record, sizeof call);
    return (Origin){call.surface, call.header.cause, (call.flags & records_agent_activated) != 0};
}

static Origin error_origin(const uint8_t *record) {
    RecordsError error;
    memcpy(&error, record, sizeof error);
    return (Origin){error.surface, error.header.cause, false};
}

static Origin origin_of(const uint8_t *record, uint32_t kind) {
    switch (kind) {
    case records_kind_action:
        return action_origin(record);
    case records_kind_agent_call:
        return call_origin(record);
    case records_kind_error:
        return error_origin(record);
    default:
        return (Origin){RECORDS_NONE, 0, false};
    }
}

bool page_gone(Protocol *protocol, const uint8_t *record, uint32_t kind) {
    Origin origin = origin_of(record, kind);
    uint32_t now = protocol->outbox.sequence;
    if (origin.surface >= records_cap_surface || now - origin.seen <= now - protocol->surfaces.emptied_at[origin.surface]) {
        return false;
    }
    protocol->press.lost = protocol->press.lost || origin.person;
    protocol->action_metadata.held = protocol->action_metadata.held && kind != records_kind_action;
    return true;
}

void press_tell(Protocol *protocol) {
    protocol->press.lost = protocol->press.lost && !protocol_act_lost(protocol);
}
