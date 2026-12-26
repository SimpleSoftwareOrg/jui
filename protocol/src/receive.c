#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static uint32_t receive_status(bool written, bool valid) {
    if (!valid) {
        return receive_bad;
    }
    return written ? receive_ok : receive_blocked;
}

static bool answer(Protocol *protocol, const uint8_t *record, uint32_t kind, bool *valid) {
    switch (kind) {
    case records_kind_action:
        return action_json(protocol, record, valid);
    case records_kind_error:
        return error_json(protocol, record, valid);
    case records_kind_function_result:
        return result_json(protocol, record, valid);
    default:
        *valid = false;
        return false;
    }
}

static uint32_t receive_one(Protocol *protocol, const uint8_t *record, uint32_t kind) {
    if (kind == records_kind_agent_call) {
        return agent_receive(protocol, record);
    }
    if (kind == records_kind_hello) {
        RecordsHello hello;
        memcpy(&hello, record, sizeof hello);
        return records_hello_matches(&hello) ? receive_ok : receive_bad;
    }
    if (kind == records_kind_open_url) {
        return receive_ok;
    }
    if (kind == records_kind_action && action_outlived(protocol, record)) {
        press_lose(protocol);
        return receive_ok;
    }
    bool valid = true;
    bool written = answer(protocol, record, kind, &valid);
    return receive_status(written, valid);
}

static uint32_t receive_kind(const uint8_t *record) {
    RecordsHeader header = {0, 0, 0, 0};
    memcpy(&header, record, sizeof header);
    return header.kind;
}

static uint32_t receive_all(Protocol *protocol, const uint8_t *records, uint32_t length) {
    uint32_t place = 0;
    while (records != NULL && place < length) {
        uint32_t size = records_check(records + place, length - place);
        uint32_t status = size == 0 ? receive_bad : receive_one(protocol, records + place, receive_kind(records + place));
        bool empty = protocol->json.used == protocol->json.drained;
        if (status == receive_wait || (status == receive_blocked && !empty)) {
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

uint32_t protocol_receive(Protocol *protocol, const uint8_t *records, uint32_t length) {
    uint32_t taken = receive_all(protocol, records, length);
    press_tell(protocol);
    return taken;
}
