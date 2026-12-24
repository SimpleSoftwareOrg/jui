#include <string.h>

#include "protocol/catalogs/known.h"
#include "protocol/protocol.h"
#include "runner.h"

enum {
    line_capacity = 65536,
    line_feed = 10
};

static Protocol protocol;
static uint8_t input[line_capacity];
static bool raw;

static bool report_told(FILE *out, uint32_t message) {
    uint32_t length = 0;
    const uint8_t *records = protocol_records(&protocol, &length);
    bool written = !raw || fwrite(records, 1, length, out) == length;
    for (uint32_t offset = 0; offset < length;) {
        const RecordsError *error = (const void *)(records + offset);
        if (!raw && error->header.kind == records_kind_error) {
            written = fprintf(out, "%u {\"page\":%u}\n", message, error->code) > 0 && written;
        }
        offset += error->header.length;
    }
    protocol_records_drained(&protocol, length);
    return written;
}

static bool report(FILE *out, uint32_t message) {
    uint32_t length = 0;
    if (!report_told(out, message)) {
        return false;
    }
    const uint8_t *json = protocol_json(&protocol, &length);
    if (length == 0 || raw) {
        protocol_json_drained(&protocol, length);
        return true;
    }
    bool written = fprintf(out, "%u ", message) > 0 && fwrite(json, 1, length, out) == length;
    protocol_json_drained(&protocol, length);
    return written;
}

static bool feed(FILE *out, uint32_t message, uint32_t length) {
    uint32_t done = 0;
    while (done < length) {
        uint32_t used = protocol_feed(&protocol, input + done, length - done);
        uint32_t held = 0;
        const uint8_t *records = protocol_records(&protocol, &held);
        (void)records;
        if (!report(out, message) || (used == 0 && held == 0)) {
            return false;
        }
        done += used;
    }
    return true;
}

bool runner_messages(FILE *source, FILE *out, bool records_wanted) {
    raw = records_wanted;
    ProtocolConfig config = {false, protocol_catalog_known, protocol_catalog_known_count};
    protocol_open(&protocol, &config);
    uint32_t message = 0;
    uint32_t length = 0;
    bool done = true;
    int next = fgetc(source);
    while (done && next != EOF) {
        input[length] = (uint8_t)next;
        length++;
        if (next == line_feed || length == sizeof input) {
            done = feed(out, message, length);
            length = 0;
        }
        message += next == line_feed ? 1 : 0;
        next = fgetc(source);
    }
    return done && ferror(source) == 0 && feed(out, message, length);
}
