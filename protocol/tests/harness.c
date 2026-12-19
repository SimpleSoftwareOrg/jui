#include <stddef.h>
#include <string.h>

#include "harness.h"

enum { stall_limit = 8 };

void harness_open(Protocol *protocol, bool strict, const ProtocolCatalog *const *catalogs, uint32_t count) {
    ProtocolConfig config = {strict, catalogs, count};
    protocol_open(protocol, &config);
}

void harness_reset(Capture *capture) {
    capture->records_used = 0;
    capture->json_used = 0;
    capture->text_used = 0;
    capture->short_feeds = 0;
    capture->stalled = false;
}

const uint8_t *harness_records(const Capture *capture) {
    const void *view = capture->records;
    return view;
}

void harness_drain(Protocol *protocol, Capture *capture) {
    uint32_t length = 0;
    const uint8_t *bytes = protocol_records(protocol, &length);
    uint8_t *records = (uint8_t *)capture->records;
    if (length > 0 && capture->records_used + length <= sizeof capture->records) {
        memcpy(records + capture->records_used, bytes, length);
        capture->records_used += length;
    }
    protocol_records_drained(protocol, length);
    bytes = protocol_json(protocol, &length);
    if (length > 0 && capture->json_used + length <= sizeof capture->json) {
        memcpy(capture->json + capture->json_used, bytes, length);
        capture->json_used += length;
    }
    protocol_json_drained(protocol, length);
}

void harness_feed(Protocol *protocol, const uint8_t *input, uint32_t length, Capture *capture) {
    uint32_t done = 0;
    uint32_t stalls = 0;
    while (done < length && stalls < stall_limit) {
        uint32_t used = protocol_feed(protocol, input + done, length - done);
        capture->short_feeds += done + used < length ? 1 : 0;
        stalls = used == 0 ? stalls + 1 : 0;
        done += used;
        harness_drain(protocol, capture);
    }
    capture->stalled = capture->stalled || done < length;
}

void harness_lazy(Protocol *protocol, const uint8_t *input, uint32_t length, Capture *capture) {
    uint32_t done = 0;
    uint32_t stalls = 0;
    while (done < length && stalls < stall_limit) {
        uint32_t used = protocol_feed(protocol, input + done, length - done);
        done += used;
        if (done < length) {
            capture->short_feeds++;
            harness_drain(protocol, capture);
        }
        stalls = used == 0 ? stalls + 1 : 0;
    }
    capture->stalled = capture->stalled || done < length;
}

void harness_finish(Protocol *protocol, Capture *capture) {
    for (uint32_t i = 0; i < stall_limit; i++) {
        protocol_finish(protocol);
        harness_drain(protocol, capture);
    }
}

void harness_run(Protocol *protocol, const char *input, uint32_t piece, Capture *capture) {
    uint32_t length = (uint32_t)strlen(input);
    const uint8_t *bytes = (const uint8_t *)input;
    uint32_t step = piece == 0 ? length : piece;
    for (uint32_t done = 0; done < length; done += step) {
        uint32_t size = length - done < step ? length - done : step;
        harness_feed(protocol, bytes + done, size, capture);
    }
    harness_finish(protocol, capture);
}
