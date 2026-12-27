#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "harness.h"
#include "protocol/protocol.h"
#include "walk.h"

static Protocol whole;
static Protocol chunked;
static Capture whole_capture;
static Capture chunked_capture;
static uint64_t aligned_input[65536];

enum { input_cap = 262144, piece_cap = 97, seed_default = 7, catalogs_bit = 4 };

static const uint32_t lcg_multiplier = 1103515245;
static const uint32_t lcg_increment = 12345;
static const uint32_t random_mask = 0x7FFF;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t next_random(uint32_t *state) {
    *state = *state * lcg_multiplier + lcg_increment;
    return (*state >> 16) & random_mask;
}

static void feed_chunked(const uint8_t *data, uint32_t length, uint32_t seed) {
    uint32_t state = seed;
    for (uint32_t done = 0; done < length;) {
        uint32_t piece = next_random(&state) % piece_cap + 1;
        piece = piece > length - done ? length - done : piece;
        harness_feed(&chunked, data + done, piece, &chunked_capture);
        done += piece;
    }
    harness_finish(&chunked, &chunked_capture);
}

static bool every_record_checks(const Capture *capture) {
    const uint8_t *bytes = harness_records(capture);
    WalkCounts counts = {0, 0, 0, 0};
    for (uint32_t offset = 0; offset < capture->records_used;) {
        uint32_t length = records_check(bytes + offset, capture->records_used - offset);
        if (length == 0) {
            return false;
        }
        offset += length;
    }
    return walk_records(bytes, capture->records_used, &counts) && counts.records > 0;
}

static bool same(const Capture *left, const Capture *right) {
    return left->records_used == right->records_used && left->json_used == right->json_used &&
           memcmp(left->records, right->records, left->records_used) == 0 && memcmp(left->json, right->json, left->json_used) == 0;
}

static void number_presses(Protocol *protocol) {
    static const uint64_t session = 0x0123456789abcdefull;
    protocol_press_session(protocol, session);
    protocol->press.sent = protocol->press.numbered;
}

static void open_both(uint8_t first) {
    bool strict = (first & 1) != 0;
    ProtocolConfig config = protocol_config_default();
    if ((first & catalogs_bit) == 0) {
        config.catalogs = NULL;
        config.catalog_count = 0;
    }
    harness_open(&whole, strict, config.catalogs, config.catalog_count);
    harness_open(&chunked, strict, config.catalogs, config.catalog_count);
    number_presses(&whole);
    number_presses(&chunked);
}

static bool room_agrees(const Protocol *protocol) {
    return protocol->data.room_bytes <= records_cap_data_bytes && (protocol->data.live != 0 || protocol->data.room_bytes == 0);
}

static bool both_hold(void) {
    bool room = room_agrees(&whole) && room_agrees(&chunked);
    return room && every_record_checks(&whole_capture) && same(&whole_capture, &chunked_capture) && !whole_capture.stalled;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t length = size > input_cap ? input_cap : (uint32_t)size;
    open_both(length > 0 ? data[0] : 0);
    harness_reset(&whole_capture);
    harness_reset(&chunked_capture);
    harness_feed(&whole, data, length, &whole_capture);
    harness_finish(&whole, &whole_capture);
    feed_chunked(data, length, length > 0 ? data[length - 1] : seed_default);
    if (!both_hold()) {
        __builtin_trap();
    }
    uint32_t inbound = length > sizeof aligned_input ? (uint32_t)sizeof aligned_input : length;
    memcpy(aligned_input, data, inbound);
    if (protocol_receive(&whole, (const uint8_t *)aligned_input, inbound) > inbound) {
        __builtin_trap();
    }
    return 0;
}
