#include "platform/web/protocol/glue.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "protocol/catalogs/known.h"
#include "protocol/protocol.h"

typedef struct {
    Protocol protocol;
    _Alignas(records_align) uint8_t json_inbox[glue_json_inbox_bytes];
    _Alignas(records_align) uint8_t record_inbox[glue_record_inbox_bytes];
    uint8_t pending[glue_pending_bytes];
    uint32_t pending_used;
    uint32_t records_held;
    uint32_t records_returned;
    uint32_t json_returned;
    uint32_t refused;
    bool restarting;
} Glue;

static Glue glue;

static ProtocolConfig glue_config(void) {
    ProtocolConfig config = {false, protocol_catalog_known, protocol_catalog_known_count};
    return config;
}

void proto_start(void) {
    ProtocolConfig config = glue_config();
    protocol_open(&glue.protocol, &config);
    glue.pending_used = 0;
    glue.records_held = 0;
    glue.records_returned = 0;
    glue.json_returned = 0;
    glue.refused = 0;
    glue.restarting = false;
}

void proto_press_session(uint32_t high, uint32_t low) {
    enum { word_bits = 32 };
    protocol_press_session(&glue.protocol, (uint64_t)high << word_bits | low);
}

uint32_t proto_json_inbox_capacity(void) {
    return glue_json_inbox_bytes;
}

uint8_t *proto_json_inbox_address(void) {
    return glue.json_inbox;
}

uint32_t proto_record_inbox_capacity(void) {
    return glue_record_inbox_bytes - glue.records_held;
}

uint8_t *proto_record_inbox_address(void) {
    return glue.record_inbox + glue.records_held;
}

static uint32_t records_waiting(void) {
    uint32_t length = 0;
    (void)protocol_records(&glue.protocol, &length);
    return length;
}

static uint32_t json_waiting(void) {
    uint32_t length = 0;
    (void)protocol_json(&glue.protocol, &length);
    return length;
}

static void drain_returned(void) {
    protocol_records_drained(&glue.protocol, glue.records_returned);
    protocol_json_drained(&glue.protocol, glue.json_returned);
    glue.records_returned = 0;
    glue.json_returned = 0;
}

static uint32_t feed_once(void) {
    uint32_t used = protocol_feed(&glue.protocol, glue.pending, glue.pending_used);
    memmove(glue.pending, glue.pending + used, glue.pending_used - used);
    glue.pending_used -= used;
    return used;
}

static void feed_pending(void) {
    bool moving = true;
    while (moving) {
        uint32_t used = feed_once();
        uint32_t errors = json_waiting();
        bool json_blocked = glue.pending_used > 0 && records_waiting() <= protocol_record_reserve_bytes;
        if (json_blocked) {
            protocol_json_drained(&glue.protocol, errors);
        }
        moving = json_blocked && (used > 0 || errors > 0);
    }
}

static bool hold(uint32_t length) {
    if (length > glue_json_inbox_bytes || length > glue_pending_bytes - glue.pending_used) {
        return false;
    }
    memcpy(glue.pending + glue.pending_used, glue.json_inbox, length);
    glue.pending_used += length;
    return true;
}

uint32_t proto_feed(uint32_t length) {
    drain_returned();
    feed_pending();
    if (length > 0 && !hold(length)) {
        glue.refused++;
        return 0;
    }
    feed_pending();
    glue.records_returned = records_waiting();
    return glue.records_returned;
}

const uint8_t *proto_outbox_address(void) {
    uint32_t length = 0;
    return protocol_records(&glue.protocol, &length);
}

uint32_t proto_failures(void) {
    return glue.protocol.errors + glue.protocol.refused + glue.refused;
}

uint32_t proto_json_take(void) {
    drain_returned();
    glue.json_returned = json_waiting();
    return glue.json_returned;
}

uint32_t proto_actions(uint32_t length) {
    drain_returned();
    bool fits = length <= proto_record_inbox_capacity();
    glue.refused += fits ? 0 : 1;
    glue.protocol.press.lost = glue.protocol.press.lost || !fits;
    glue.records_held += fits ? length : 0;
    uint32_t taken = protocol_receive(&glue.protocol, glue.record_inbox, glue.records_held);
    glue.records_held -= taken;
    memmove(glue.record_inbox, glue.record_inbox + taken, glue.records_held);
    glue.json_returned = json_waiting();
    return glue.json_returned;
}

const uint8_t *proto_json_outbox_address(void) {
    uint32_t length = 0;
    return protocol_json(&glue.protocol, &length);
}

void proto_discard(void) {
    glue.pending_used = 0;
    protocol_discard(&glue.protocol);
}

uint32_t proto_restart(void) {
    drain_returned();
    proto_discard();
    glue.protocol.json.left_out = false;
    protocol_json_drained(&glue.protocol, json_waiting());
    glue.restarting = !protocol_close_surfaces(&glue.protocol);
    glue.records_returned = glue.restarting ? 0 : records_waiting();
    return glue.records_returned;
}

uint32_t proto_act_lost(void) {
    drain_returned();
    glue.records_returned = protocol_act_lost(&glue.protocol) ? records_waiting() : 0;
    return glue.records_returned;
}

uint32_t proto_capabilities(void) {
    ProtocolConfig config = glue_config();
    return protocol_capabilities(&config, glue.json_inbox, glue_json_inbox_bytes);
}

uint32_t proto_idle(void) {
    bool idle = !glue.restarting && glue.pending_used == 0 && protocol_idle(&glue.protocol);
    return idle ? 1 : 0;
}
