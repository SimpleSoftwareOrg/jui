#include <stddef.h>
#include <string.h>
#include <time.h>

#include "conformance/tests/runner/internal.h"

enum {
    payload_bytes = 2097152,
    timed_runs = 5,
    digit_room = 12,
    decimal_base = 10,
    nanos_per_second = 1000000000,
    error_shown = 240
};

typedef struct {
    uint8_t bytes[payload_bytes];
    uint32_t used;
    bool full;
} Payload;

static Payload payload;
static uint64_t samples[timed_runs];
static const char marker[] = "{i}";
static const char digit_chars[] = "0123456789";
static const uint8_t newline[] = "\n";

static void put(const char *text, uint32_t length) {
    if (length > payload_bytes - payload.used) {
        payload.full = true;
        return;
    }
    memcpy(payload.bytes + payload.used, text, length);
    payload.used += length;
}

static void put_number(uint32_t value) {
    char digits[digit_room];
    uint32_t start = digit_room;
    do {
        start--;
        digits[start] = digit_chars[value % decimal_base];
        value /= decimal_base;
    } while (value > 0 && start > 0);
    put(digits + start, digit_room - start);
}

static void put_copy(const char *text, uint32_t index) {
    const char *found = strstr(text, marker);
    while (found != NULL) {
        put(text, (strlen(text) - strlen(found)) & UINT32_MAX);
        put_number(index);
        text = found + sizeof marker - 1;
        found = strstr(text, marker);
    }
    put(text, strlen(text) & UINT32_MAX);
}

static void put_piece(const ConformancePiece *piece, uint32_t size) {
    if (!piece->repeat) {
        put(piece->text, strlen(piece->text) & UINT32_MAX);
        return;
    }
    for (uint32_t i = 0; i < size; i++) {
        if (i > 0) {
            put(piece->separator, strlen(piece->separator) & UINT32_MAX);
        }
        put_copy(piece->text, i);
    }
}

static bool write_payload(const ConformanceScaling *scaling, uint32_t size) {
    payload.used = 0;
    payload.full = false;
    for (uint32_t i = 0; i < scaling->piece_count; i++) {
        put_piece(&scaling->pieces[i], size);
    }
    put((const char *)newline, 1);
    return !payload.full;
}

static uint64_t now_nanos(void) {
    struct timespec moment = {0, 0};
    if (timespec_get(&moment, TIME_UTC) != TIME_UTC) {
        return 0;
    }
    return (uint64_t)moment.tv_sec * nanos_per_second + (uint64_t)moment.tv_nsec;
}

static bool drain_all(void) {
    uint32_t length = 0;
    const uint8_t *bytes = protocol_records(&runner.protocol, &length);
    protocol_records_drained(&runner.protocol, bytes != NULL ? length : 0);
    bytes = protocol_json(&runner.protocol, &length);
    if (length > 0 && runner.verdict->length == 0) {
        VText line = {bytes, length < error_shown ? length : error_shown};
        runner_say_text(line);
    }
    protocol_json_drained(&runner.protocol, length);
    return length == 0;
}

static bool process(const ConformanceCase *test_case) {
    ProtocolConfig config = {test_case->strict, test_case->catalogs, test_case->catalog_count};
    protocol_open(&runner.protocol, &config);
    if (test_case->scaling->allowed >= 0) {
        runner.protocol.allowed = (uint32_t)test_case->scaling->allowed;
    }
    bool clean = drain_all();
    uint32_t done = 0;
    uint32_t stalls = 0;
    while (done < payload.used && stalls < runner_stall_limit) {
        uint32_t used = protocol_feed(&runner.protocol, payload.bytes + done, payload.used - done);
        stalls = used == 0 ? stalls + 1 : 0;
        done += used;
        clean = drain_all() && clean;
    }
    return clean && done == payload.used;
}

static void sort_samples(void) {
    for (uint32_t i = 1; i < timed_runs; i++) {
        uint64_t held = samples[i];
        uint32_t j = i;
        while (j > 0 && samples[j - 1] > held) {
            samples[j] = samples[j - 1];
            j--;
        }
        samples[j] = held;
    }
}

static bool median_time(const ConformanceCase *test_case, uint64_t *median) {
    bool clean = true;
    for (uint32_t i = 0; i < timed_runs; i++) {
        uint64_t started = now_nanos();
        clean = process(test_case) && clean;
        samples[i] = now_nanos() - started;
    }
    sort_samples();
    *median = samples[timed_runs / 2] > 0 ? samples[timed_runs / 2] : 1;
    return clean;
}

static bool warm_up(const ConformanceCase *test_case, uint32_t size) {
    return write_payload(test_case->scaling, size) && process(test_case);
}

static uint32_t measure(const ConformanceCase *test_case, uint64_t *small, uint64_t *large) {
    const ConformanceScaling *scaling = test_case->scaling;
    if (!warm_up(test_case, scaling->sizes[0]) || !warm_up(test_case, scaling->sizes[1])) {
        return runner_fail("the payload did not process cleanly", payload.full ? " (payload buffer full)" : "");
    }
    bool clean = write_payload(scaling, scaling->sizes[0]) && median_time(test_case, small);
    clean = clean && write_payload(scaling, scaling->sizes[1]) && median_time(test_case, large);
    return clean ? outcome_pass : runner_fail("the payload did not process cleanly while timed", "");
}

uint32_t runner_scaling_case(const ConformanceCase *test_case) {
    uint64_t small = 1;
    uint64_t large = 1;
    uint32_t outcome = measure(test_case, &small, &large);
    double ratio = (double)large / (double)small;
    if (outcome == outcome_pass && ratio > test_case->scaling->max_ratio) {
        return runner_fail("time grows faster than the payload: the ratio is over max_ratio", "");
    }
    return outcome;
}
