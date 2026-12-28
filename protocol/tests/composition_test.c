#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/catalogs/known.h"
#include "protocol/protocol.h"
#include "protocol/src/internal.h"

#define BASIC_ID "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define DOCK_ID "io.github.simplesoftwareorg.jui.dock.v1"
#define DOCK_CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" DOCK_ID "\"}}\n"
#define BASIC_CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC_ID "\"}}\n"
#define DOCK_OPEN "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
#define DOCK_END "]}}\n"
#define DOCK_MK "{\"id\":\"mk\",\"component\":\"DockMark\"}"
#define DOCK_R "{\"id\":\"r\",\"component\":\"Text\",\"@catalogId\":\"" BASIC_ID "\",\"text\":\"r\"}"
#define DOCK_A "{\"id\":\"a\",\"component\":\"Text\",\"@catalogId\":\"" BASIC_ID "\",\"text\":\"a\"}"
#define DOCK_C "{\"id\":\"c\",\"component\":\"Text\",\"@catalogId\":\"" BASIC_ID "\",\"text\":\"c\"}"
#define DOCK_X "{\"id\":\"x\",\"component\":\"Text\",\"@catalogId\":\"" BASIC_ID "\",\"text\":\"x\"}"
#define DOCK_ROOT_PAIR "{\"id\":\"root\",\"component\":\"Column\",\"@catalogId\":\"" BASIC_ID "\",\"children\":[\"good\",\"bad\"]}"
#define DOCK_ROOT_ONE "{\"id\":\"root\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":[" DOCK_THREE_TABS "],\"children\":"
#define DOCK_THREE_TABS "{\"value\":\"runs\",\"title\":\"Runs\"},{\"value\":\"alarms\",\"title\":\"Alarms\"},{\"value\":\"cost\",\"title\":\"Cost\"}"
#define DOCK_TWO_TABS "{\"value\":\"runs\",\"title\":\"Runs\"},{\"value\":\"cost\",\"title\":\"Cost\"}"
#define DOCK_DUP_TWO "{\"value\":\"runs\",\"title\":\"Runs\"},{\"value\":\"alarms\",\"title\":\"Alarms\"},{\"value\":\"runs\",\"title\":\"Again\"}"
#define DOCK_DUP_THREE "{\"value\":\"runs\",\"title\":\"Runs\"},{\"value\":\"runs\",\"title\":\"Two\"},{\"value\":\"runs\",\"title\":\"Three\"}"
#define DOCK_BASIC_TABS "{\"id\":\"root\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"A\",\"child\":\"r\"},{\"title\":\"B\",\"child\":\"c\"}]}"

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

static const char other_strings[] = "Dock\000tabs\000children\000Text";
static const CatalogProperty other_props[] = {
    {5, catalog_kind_array, 0, 0, 0, 0},
    {10, catalog_kind_child_list, 0, 0, 0, 1}
};
static const CatalogType other_types[] = {
    {0, catalog_type_declared, 0, 2, 0, 0, 0, 0, 0, 0},
    {19, catalog_type_declared, 0, 0, 0, 0, 0, 0, 0, 0}
};
static const ProtocolCatalog other_catalog = {"example.other.v1", "1.0", other_strings, NULL, other_types, other_props, NULL, 2, 0,
                                              catalog_open_components | catalog_open_functions, NULL, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const other_list[] = {&other_catalog};

static void open_dock(uint32_t allowed) {
    harness_open(&protocol, false, protocol_catalog_known, protocol_catalog_known_count);
    protocol.allowed = allowed;
}

static const char *dock_said(const char *input) {
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
    capture.json[capture.json_used] = 0;
    return (const char *)capture.json;
}

static uint32_t line_count(const char *text) {
    uint32_t count = 0;
    for (uint32_t idx = 0; text[idx] != 0; idx++) {
        count += text[idx] == '\n' ? 1 : 0;
    }
    return count;
}

static void dock_child_count_mismatch(ctest_t *test) {
    open_dock(0);
    const char *few = dock_said(DOCK_CREATE DOCK_OPEN DOCK_ROOT_ONE "[\"mk\",\"r\",\"c\"]}," DOCK_MK "," DOCK_R "," DOCK_C DOCK_END);
    CHECK_EQ_U64(test, protocol.outbox.messages, 2);
    CHECK_EQ_U64(test, protocol.surfaces.active[0], 1);
    CHECK_EQ_U64(test, line_count(few), 1);
    CHECK(test, strstr(few, "root (Dock):") != NULL && strstr(few, "/components/0/children") != NULL);
    CHECK(test, strstr(few, "has 3") != NULL && strstr(few, "expected 4") != NULL);
    open_dock(0);
    const char *many = dock_said(DOCK_CREATE DOCK_OPEN DOCK_ROOT_ONE "[\"mk\",\"r\",\"a\",\"c\",\"x\"]},"
                                 DOCK_MK "," DOCK_R "," DOCK_A "," DOCK_C "," DOCK_X DOCK_END);
    CHECK_EQ_U64(test, protocol.outbox.messages, 2);
    CHECK_EQ_U64(test, line_count(many), 1);
    CHECK(test, strstr(many, "root (Dock):") != NULL && strstr(many, "has 5") != NULL && strstr(many, "expected 4") != NULL);
}

static void dock_duplicate_tab_value(ctest_t *test) {
    open_dock(0);
    const char *two = dock_said(DOCK_CREATE DOCK_OPEN
                                "{\"id\":\"root\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":[" DOCK_DUP_TWO
                                "],\"children\":[\"mk\",\"r\",\"a\",\"c\"]}," DOCK_MK "," DOCK_R "," DOCK_A "," DOCK_C DOCK_END);
    CHECK_EQ_U64(test, protocol.outbox.messages, 2);
    CHECK_EQ_U64(test, protocol.surfaces.active[0], 1);
    CHECK_EQ_U64(test, line_count(two), 1);
    CHECK(test, strstr(two, "root (Dock):") != NULL && strstr(two, "/components/0/tabs/2/value") != NULL);
    CHECK(test, strstr(two, "\\\"runs\\\"") != NULL);
    open_dock(0);
    const char *three = dock_said(DOCK_CREATE DOCK_OPEN
                                  "{\"id\":\"root\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":[" DOCK_DUP_THREE
                                  "],\"children\":[\"mk\",\"r\",\"a\",\"c\"]}," DOCK_MK "," DOCK_R "," DOCK_A "," DOCK_C DOCK_END);
    CHECK_EQ_U64(test, line_count(three), 1);
    CHECK(test, strstr(three, "root (Dock):") != NULL && strstr(three, "\\\"runs\\\"") != NULL);
}

static void dock_valid_and_resend(ctest_t *test) {
    open_dock(protocol_allow_orphans);
    const char *right = dock_said(DOCK_CREATE DOCK_OPEN DOCK_ROOT_ONE "[\"mk\",\"r\",\"a\",\"c\"]}," DOCK_MK "," DOCK_R "," DOCK_A "," DOCK_C DOCK_END);
    CHECK_EQ_STR(test, right, "");
    const char *wrong = dock_said(DOCK_OPEN DOCK_ROOT_ONE "[\"mk\",\"r\",\"c\"]}" DOCK_END);
    CHECK_EQ_U64(test, protocol.outbox.messages, 3);
    CHECK_EQ_U64(test, line_count(wrong), 1);
    CHECK(test, strstr(wrong, "root (Dock):") != NULL);
    const char *cured = dock_said(DOCK_OPEN DOCK_ROOT_ONE "[\"mk\",\"r\",\"a\",\"c\"]}" DOCK_END);
    CHECK_EQ_STR(test, cured, "");
    const char *again = dock_said(DOCK_OPEN DOCK_ROOT_ONE "[\"mk\",\"r\",\"c\"]}" DOCK_END);
    CHECK_EQ_U64(test, protocol.outbox.messages, 5);
    CHECK_EQ_U64(test, line_count(again), 1);
    CHECK(test, strstr(again, "root (Dock):") != NULL);
}

static void dock_beside_cases(ctest_t *test) {
    open_dock(protocol_allow_dangling);
    const char *late = dock_said(DOCK_CREATE DOCK_OPEN
                                 "{\"id\":\"root\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":[" DOCK_TWO_TABS
                                 "],\"children\":[\"mk\",\"r\",\"later\"]}," DOCK_MK "," DOCK_R DOCK_END);
    CHECK_EQ_STR(test, late, "");
    CHECK_EQ_STR(test, dock_said(DOCK_OPEN "{\"id\":\"later\",\"component\":\"Text\",\"@catalogId\":\"" BASIC_ID "\",\"text\":\"l\"}" DOCK_END), "");
    open_dock(0);
    const char *path = dock_said(DOCK_CREATE DOCK_OPEN
                                 "{\"id\":\"root\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":{\"@path\":\"/tabs\"},"
                                 "\"children\":[\"mk\",\"r\"]}," DOCK_MK "," DOCK_R DOCK_END);
    CHECK_EQ_U64(test, protocol.outbox.messages, 1);
    CHECK_EQ_U64(test, line_count(path), 1);
    CHECK(test, strstr(path, "a path") != NULL && strstr(path, "duplicate") == NULL && strstr(path, "expected") == NULL);
    open_dock(0);
    const char *nomark = dock_said(DOCK_CREATE DOCK_OPEN
                                   "{\"id\":\"root\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":[" DOCK_TWO_TABS
                                   "],\"children\":[\"r\",\"a\",\"c\"]}," DOCK_R "," DOCK_A "," DOCK_C DOCK_END);
    CHECK_EQ_STR(test, nomark, "");
}

static void dock_two_and_other_catalogs(ctest_t *test) {
    open_dock(0);
    const char *pair = dock_said(DOCK_CREATE DOCK_OPEN DOCK_ROOT_PAIR ","
                                 "{\"id\":\"good\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":[" DOCK_TWO_TABS
                                 "],\"children\":[\"mk\",\"r\",\"c\"]},"
                                 "{\"id\":\"bad\",\"component\":\"Dock\",\"layout\":\"tabs(runs)\",\"tabs\":[" DOCK_TWO_TABS
                                 "],\"children\":[\"mk\",\"a\"]}," DOCK_MK "," DOCK_R "," DOCK_A "," DOCK_C DOCK_END);
    CHECK_EQ_U64(test, line_count(pair), 1);
    CHECK(test, strstr(pair, "bad (Dock):") != NULL && strstr(pair, "good") == NULL);
    harness_open(&protocol, false, other_list, 1);
    protocol.allowed = protocol_allow_all;
    const char *other_msg = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"example.other.v1\",\"components\":["
                            "{\"id\":\"root\",\"component\":\"Dock\",\"tabs\":[{\"value\":\"a\",\"title\":\"A\"},"
                            "{\"value\":\"a\",\"title\":\"B\"}],\"children\":[\"r\"]},{\"id\":\"r\",\"component\":\"Text\"}" DOCK_END;
    CHECK_EQ_STR(test, dock_said(other_msg), "");
    open_dock(0);
    CHECK_EQ_STR(test, dock_said(BASIC_CREATE DOCK_OPEN DOCK_BASIC_TABS ","
                                 "{\"id\":\"r\",\"component\":\"Text\",\"text\":\"r\"},"
                                 "{\"id\":\"c\",\"component\":\"Text\",\"text\":\"c\"}" DOCK_END), "");
}

CTEST_SUITE("composition",
            {"the_first_fault_is_the_first_component_and_its_parent", the_first_fault_is_the_first_component_and_its_parent},
            {"parents_are_checked_in_one_pass", parents_are_checked_in_one_pass},
            {"dock_child_count_mismatch", dock_child_count_mismatch},
            {"dock_duplicate_tab_value", dock_duplicate_tab_value},
            {"dock_valid_and_resend", dock_valid_and_resend},
            {"dock_beside_cases", dock_beside_cases},
            {"dock_two_and_other_catalogs", dock_two_and_other_catalogs})
