#define _POSIX_C_SOURCE 200809L

#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "platform/linux/transport/tools/describe.h"
#include "platform/linux/transport/transport.h"
#include "rt/conv.h"
#include "rt/platform.h"

enum { give_up_failures = 3, slice_milliseconds = 100, microseconds_per_second = 1000000, nanoseconds_per_microsecond = 1000, microseconds_per_millisecond = 1000 };

static Transport transport;
static DescribeLine line;

static uint64_t now_microseconds(void) {
    struct timespec now;
    uint32_t seconds = 0;
    uint32_t nanoseconds = 0;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0 || conv_i64_to_u32(now.tv_sec, &seconds) != CONV_OK ||
        conv_i64_to_u32(now.tv_nsec, &nanoseconds) != CONV_OK) {
        return 0;
    }
    uint64_t whole = seconds;
    return whole * microseconds_per_second + nanoseconds / nanoseconds_per_microsecond;
}

static uint32_t print_records(void) {
    uint32_t length = 0;
    const uint8_t *bytes = transport_records(&transport, &length);
    uint32_t place = 0;
    while (place < length) {
        uint32_t size = describe_record(bytes + place, length - place, &line);
        if (size == 0) {
            break;
        }
        RecordsHeader header;
        memcpy(&header, bytes + place, sizeof header);
        if (printf("%u %s\n", header.sequence, line.text) < 0) {
            break;
        }
        place += size;
    }
    transport_records_drained(&transport, place);
    return place;
}

static int32_t wait_milliseconds(uint64_t now) {
    uint64_t due = transport_wake_at(&transport);
    if (due <= now) {
        return 0;
    }
    return (due - now) / microseconds_per_millisecond < slice_milliseconds ? 1 : slice_milliseconds;
}

static void report(uint32_t *state, uint32_t *failures) {
    const TransportStatus *status = transport_status(&transport);
    bool changed = status->state != *state || status->failures != *failures;
    if (changed && fprintf(stderr, "a2ui_fetch: state %u, error %s, http status %u, failures %u\n", status->state, transport_error_name(status->error),
                status->http_status, status->failures) < 0) {
        *failures = give_up_failures;
        return;
    }
    *state = status->state;
    *failures = status->failures;
}

static int32_t run(void) {
    struct pollfd descriptors[transport_poll_count];
    uint32_t state = UINT32_MAX;
    uint32_t failures = 0;
    for (;;) {
        uint64_t now = now_microseconds();
        transport_step(&transport, now);
        while (print_records() > 0) {
            transport_step(&transport, now);
        }
        report(&state, &failures);
        if (state == transport_state_ended || failures >= give_up_failures) {
            return state == transport_state_ended ? 0 : 1;
        }
        uint32_t count = transport_descriptors(&transport, descriptors, transport_poll_count);
        if (poll(descriptors, count, wait_milliseconds(now)) < 0) {
            return 1;
        }
    }
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: a2ui_fetch URL [ACTIONS_URL]   (http://host:port/path, ws://host:port/path or unix:/path)\n");
        return 2;
    }
    TransportConfig config;
    memset(&config, 0, sizeof config);
    config.stream_url = argv[1];
    config.action_url = argc == 3 ? argv[2] : NULL;
    if (!transport_open(&transport, &config)) {
        fprintf(stderr, "a2ui_fetch: bad URL (%s)\n", transport_error_name(transport_status(&transport)->error));
        return 2;
    }
    int32_t status = run();
    transport_close(&transport);
    return fflush(stdout) == 0 ? status : 1;
}
