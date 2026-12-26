#include <string.h>

#include "protocol/src/internal.h"

void protocol_press_session(Protocol *protocol, uint64_t number) {
    protocol->press.session = number;
    protocol->press.numbered = true;
}

bool action_outlived(const Protocol *protocol, const uint8_t *record) {
    RecordsAction action;
    memcpy(&action, record, sizeof action);
    if (action.surface >= records_cap_surface) {
        return false;
    }
    uint32_t now = protocol->outbox.sequence;
    return now - action.seen > now - protocol->surfaces.emptied_at[action.surface];
}

void press_lose(Protocol *protocol) {
    protocol->press.lost = true;
    protocol->action_metadata.held = false;
}

void press_tell(Protocol *protocol) {
    protocol->press.lost = protocol->press.lost && !protocol_act_lost(protocol);
}
