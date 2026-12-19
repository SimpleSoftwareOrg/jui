#include <string.h>

#include "platform/native/replay/src/internal.h"

struct session_state {
    Protocol protocol;
    PackagesProtocol linked;
    uint32_t used;
    _Alignas(records_align) uint8_t records[replay_session_bytes];
};

static struct session_state produced;

static bool drain(void) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&produced.protocol, &length);
    if (length > sizeof produced.records - produced.used) {
        return false;
    }
    memcpy(produced.records + produced.used, records, length);
    produced.used += length;
    protocol_records_drained(&produced.protocol, length);
    return true;
}

bool session_produce(const PackagesList *list, JuiBytes session) {
    produced.used = 0;
    if (!packages_protocol(list, &produced.linked)) {
        return false;
    }
    protocol_open(&produced.protocol, &produced.linked.config);
    uint32_t fed = 0;
    bool room = true;
    bool moving = true;
    while (room && moving && fed < session.length) {
        uint32_t taken = protocol_feed(&produced.protocol, session.bytes + fed, session.length - fed);
        fed += taken;
        uint32_t before = produced.used;
        room = drain();
        moving = taken > 0 || produced.used > before;
    }
    protocol_finish(&produced.protocol);
    return drain() && room && fed == session.length;
}

JuiBytes session_records(void) {
    JuiBytes records = {produced.records, produced.used};
    return records;
}
