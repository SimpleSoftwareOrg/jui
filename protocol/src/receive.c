#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { receive_ok = 0, receive_blocked = 1, receive_bad = 2 };

static uint32_t receive_status(bool written, bool valid) {
    if (!valid) {
        return receive_bad;
    }
    return written ? receive_ok : receive_blocked;
}

static uint32_t receive_one(Protocol *protocol, const uint8_t *record, uint32_t kind) {
    if (kind == records_kind_hello) {
        RecordsHello hello;
        memcpy(&hello, record, sizeof hello);
        return records_hello_matches(&hello) ? receive_ok : receive_bad;
    }
    if (kind == records_kind_action) {
        bool valid = true;
        bool written = action_json(protocol, record, &valid);
        return receive_status(written, valid);
    }
    if (kind == records_kind_error) {
        bool valid = true;
        bool written = error_json(protocol, record, &valid);
        return receive_status(written, valid);
    }
    return receive_bad;
}

static uint32_t receive_kind(const uint8_t *record) {
    RecordsHeader header = {0, 0, 0, 0};
    memcpy(&header, record, sizeof header);
    return header.kind;
}

uint32_t protocol_receive(Protocol *protocol, const uint8_t *records, uint32_t length) {
    uint32_t place = 0;
    while (records != NULL && place < length) {
        uint32_t size = records_check(records + place, length - place);
        uint32_t status = size == 0 ? receive_bad : receive_one(protocol, records + place, receive_kind(records + place));
        bool empty = protocol->json.used == protocol->json.drained;
        if (status == receive_blocked && !empty) {
            return place;
        }
        if (status == receive_bad) {
            protocol->refused++;
            return length;
        }
        protocol->refused += status == receive_blocked ? 1 : 0;
        place += size;
    }
    return length;
}
