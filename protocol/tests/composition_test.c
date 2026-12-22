#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"
#include "protocol/src/internal.h"

enum {
    part_count = 4,
    mention_cap = 3,
    no_part = -1,
    order_count = 24,
    crowd = 100
};

static Protocol protocol;
static Capture capture;

static const char strings[] = "Column\000Header\000Row\000Panel\000Text";
static const uint16_t names[] = {0, 7};
static const CatalogType types[] = {
    {0, 0, 0, 0, 0, 0, 1, 1, 0, 0},
    {7, 0, 0, 0, 0, 1, 0, 0, 0, 0},
    {14, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {18, 0, 0, 0, 0, 1, 1, 1, 0, 0},
    {24, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};
static const ProtocolCatalog composed = {"composed", "1.0", strings, names, types, NULL, NULL, 5, 0, catalog_open_functions,
                                         NULL, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const composed_list[] = {&composed};

typedef struct {
    const char *text;
    const char *fault;
    int32_t mentions[mention_cap];
} Part;

typedef struct {
    Part parts[part_count];
} Screen;

static const Screen screens[] = {
    {{{"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"h\",\"c\"]}", NULL, {0, 1, 2}},
      {"{\"id\":\"h\",\"component\":\"Header\"}", "", {1, no_part, no_part}},
      {"{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"t\"]}", "/children/0", {2, 3, no_part}},
      {"{\"id\":\"t\",\"component\":\"Text\"}", NULL, {3, no_part, no_part}}}},
    {{{"{\"id\":\"root\",\"component\":\"Header\",\"children\":[\"r\"]}", "", {0, 1, no_part}},
      {"{\"id\":\"r\",\"component\":\"Row\",\"children\":[\"p\"]}", NULL, {1, 2, no_part}},
      {"{\"id\":\"p\",\"component\":\"Panel\",\"children\":[\"t\"]}", "", {2, 3, no_part}},
      {"{\"id\":\"t\",\"component\":\"Text\"}", NULL, {3, no_part, no_part}}}},
    {{{"{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"h\",\"r\"]}", "/children/1", {0, 1, 2}},
      {"{\"id\":\"h\",\"component\":\"Header\"}", "", {1, no_part, no_part}},
      {"{\"id\":\"r\",\"component\":\"Row\",\"children\":[\"h\"]}", NULL, {2, 1, no_part}},
      {"{\"id\":\"t\",\"component\":\"Panel\"}", NULL, {3, no_part, no_part}}}}
};

static void run(const char *input) {
    harness_open(&protocol, false, composed_list, 1);
    protocol.allowed = protocol_allow_all;
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static void order_of(uint32_t number, uint32_t *order) {
    uint32_t left[part_count] = {0, 1, 2, 3};
    for (uint32_t i = 0; i < part_count; i++) {
        uint32_t rest = part_count - i;
        uint32_t taken = number % rest;
        number /= rest;
        order[i] = left[taken];
        left[taken] = left[rest - 1];
    }
}

static void write_message(const Screen *screen, const uint32_t *order) {
    input_start();
    input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"composed\",\"components\":[");
    for (uint32_t i = 0; i < part_count; i++) {
        input_put(i == 0 ? "" : ",");
        input_put(screen->parts[order[i]].text);
    }
    input_put("]}}\n");
}

static uint32_t place_of(const uint32_t *order, uint32_t part) {
    uint32_t place = 0;
    while (place + 1 < part_count && order[place] != part) {
        place++;
    }
    return place;
}

static int32_t first_faulty(const Screen *screen, const uint32_t *order) {
    for (uint32_t i = 0; i < part_count * mention_cap; i++) {
        int32_t part = screen->parts[order[i / mention_cap]].mentions[i % mention_cap];
        if (part != no_part && screen->parts[part].fault != NULL) {
            return part;
        }
    }
    return no_part;
}

static const char *expected_path(const Screen *screen, const uint32_t *order) {
    int32_t part = first_faulty(screen, order);
    if (part == no_part) {
        return "no fault";
    }
    input_start();
    input_put("\"path\":\"/components/");
    input_number(place_of(order, (uint32_t)part));
    input_put(screen->parts[part].fault);
    input_put("\"");
    return input_text();
}

static void check_order(ctest_t *test, const Screen *screen, uint32_t number) {
    uint32_t order[part_count];
    order_of(number, order);
    write_message(screen, order);
    run(input_text());
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK(test, capture_has(&capture, expected_path(screen, order)));
}

static void the_first_fault_is_the_first_component_and_its_parent(ctest_t *test) {
    for (uint32_t screen = 0; screen < sizeof screens / sizeof screens[0]; screen++) {
        for (uint32_t number = 0; number < order_count; number++) {
            check_order(test, &screens[screen], number);
        }
    }
}

static void write_crowd(uint32_t count) {
    input_start();
    input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"composed\",\"components\":["
              "{\"id\":\"root\",\"component\":\"Column\",\"children\":[");
    for (uint32_t i = 0; i < count; i++) {
        input_put(i == 0 ? "\"h" : ",\"h");
        input_number(i);
        input_put("\"");
    }
    input_put("]}");
    for (uint32_t i = 0; i < count; i++) {
        input_put(",{\"id\":\"h");
        input_number(i);
        input_put("\",\"component\":\"Header\"}");
    }
    input_put("]}}\n");
}

static uint32_t looked_at(ctest_t *test, uint32_t count) {
    write_crowd(count);
    run(input_text());
    CHECK_EQ_U64(test, protocol.errors, 0);
    return protocol.graph.looked_at;
}

static void parents_are_checked_in_one_pass(ctest_t *test) {
    uint32_t once = looked_at(test, crowd);
    uint32_t twice = looked_at(test, 2 * crowd);
    CHECK(test, once >= crowd);
    CHECK(test, twice <= 2 * once + part_count);
}

CTEST_SUITE("composition",
            {"the_first_fault_is_the_first_component_and_its_parent", the_first_fault_is_the_first_component_and_its_parent},
            {"parents_are_checked_in_one_pass", parents_are_checked_in_one_pass})
