#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "protocol/protocol.h"

enum { line_cap = 1024, rounds = 2000, kinds = 6, nest_depth = 80 };

static Protocol protocol;
static Capture capture;
static uint8_t line[line_cap];
static uint64_t state;

static const char *const seeds[] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"m\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/"
    "catalog.json\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"t\"]},{\"id\":\"t\",\"component\":\"Text\","
    "\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"n ${/n}\"}}}],\"dataModel\":{\"n\":[1,2.5e3,true,null,\"\\u00e9\"]}}}",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"m\",\"path\":\"/a/0/b\",\"value\":{\"@@path\":\"x\",\"k\":[[]]}}}",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"m\",\"components\":[{\"id\":\"b\",\"component\":\"Button\",\"child\":\"t\","
    "\"action\":{\"event\":{\"name\":\"go\",\"context\":{\"v\":{\"@path\":\"/n/0\"}}}}}]}}",
    "{\"version\":\"1.0\",\"callRendererFunction\":{\"functionCallId\":\"c1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/"
    "basic/catalog.json\",\"callFunction\":{\"@call\":\"formatDate\",\"args\":{\"value\":\"2026-01-01\",\"format\":\"yyyy\"}}}}",
    "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"m\"}}",
};

static const char probe[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"probe\"}}\n"
                            "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"probe\"}}\n";

static uint32_t next_random(uint32_t bound) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return bound == 0 ? 0 : (uint32_t)(state % bound);
}

static uint32_t nest(uint32_t length) {
    uint32_t place = next_random(length);
    uint32_t room = line_cap - 1 - length;
    uint32_t added = room < nest_depth ? room : nest_depth;
    memmove(line + place + added, line + place, length - place);
    memset(line + place, next_random(2) == 0 ? '[' : '{', added);
    return length + added;
}

static uint32_t mutate(uint32_t length) {
    uint32_t place = next_random(length);
    switch (next_random(kinds)) {
    case 0:
        return place;
    case 1:
        line[place] ^= (uint8_t)(1u << next_random(8));
        return length;
    case 2:
        line[place] = (uint8_t)next_random(256);
        return length;
    case 3:
        memmove(line + place, line + place + 1, length - place - 1);
        return length - 1;
    case 4:
        return length < line_cap - 1 ? (memmove(line + place + 1, line + place, length - place), line[place] = line[next_random(length)], length + 1)
                                     : length;
    default:
        return nest(length);
    }
}

static uint32_t mutated_line(uint32_t round) {
    const char *seed = seeds[round % (sizeof seeds / sizeof seeds[0])];
    uint32_t length = (uint32_t)strlen(seed);
    memcpy(line, seed, length);
    for (uint32_t i = next_random(4); i < 4 && length > 1; i++) {
        length = mutate(length);
    }
    for (uint32_t i = 0; i < length; i++) {
        line[i] = line[i] == '\n' ? ' ' : line[i];
    }
    line[length] = '\n';
    return length + 1;
}

static bool probe_clean(void) {
    if (!protocol_idle(&protocol)) {
        protocol_discard(&protocol);
    }
    harness_reset(&capture);
    harness_run(&protocol, probe, 0, &capture);
    return capture.json_used == 0 && !capture.stalled;
}

static void malformed_lines_never_stick(ctest_t *test) {
    state = 0x9e3779b97f4a7c15ull;
    harness_open(&protocol, true, protocol_catalog_defaults, protocol_catalog_default_count);
    uint32_t dirty = 0;
    for (uint32_t round = 0; round < rounds; round++) {
        uint32_t length = mutated_line(round);
        harness_reset(&capture);
        harness_feed(&protocol, line, length, &capture);
        dirty += capture.stalled ? 1 : 0;
        dirty += probe_clean() ? 0 : 1;
    }
    harness_finish(&protocol, &capture);
    CHECK_EQ_U64(test, dirty, 0);
}

static void malformed_lines_in_pieces(ctest_t *test) {
    state = 0x2545f4914f6cdd1dull;
    harness_open(&protocol, false, protocol_catalog_defaults, protocol_catalog_default_count);
    uint32_t dirty = 0;
    for (uint32_t round = 0; round < rounds; round++) {
        uint32_t length = mutated_line(round);
        line[length] = 0;
        harness_reset(&capture);
        harness_run(&protocol, (const char *)line, 1 + round % 7, &capture);
        dirty += probe_clean() ? 0 : 1;
    }
    CHECK_EQ_U64(test, dirty, 0);
}

CTEST_SUITE("mutate",
            {"malformed_lines_never_stick", malformed_lines_never_stick},
            {"malformed_lines_in_pieces", malformed_lines_in_pieces})
