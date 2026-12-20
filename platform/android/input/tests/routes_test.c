#include <string.h>

#include "ctest/ctest.h"
#include "platform/android/input/input.h"

static struct input_inbox inbox;
static struct input_routes routes;

static void reset(void) {
    memset(&routes, 0, sizeof routes);
    input_inbox_reset(&inbox, 1);
}

static void change(uint32_t how, const char *text) {
    input_route_changed(&routes, how, (const uint8_t *)text, (uint32_t)strlen(text));
}

static bool back_sends(const char *expected) {
    input_inbox_reset(&inbox, 1);
    if (!input_route_back(&routes, &inbox, 7)) {
        return false;
    }
    RecordsRoute record;
    memcpy(&record, inbox.bytes, sizeof record);
    uint32_t length = (uint32_t)strlen(expected);
    bool kind = record.header.kind == records_kind_route && record.time == 7;
    bool span = record.route.length == length && (length == 0 || memcmp(inbox.bytes + record.route.offset, expected, length) == 0);
    return kind && span;
}

static void back_pops_to_the_route_before(ctest_t *test) {
    reset();
    change(0, "orders");
    change(0, "orders/7");
    CHECK(test, back_sends("orders"));
    CHECK(test, back_sends(""));
    CHECK(test, !input_route_back(&routes, &inbox, 7));
}

static void replace_changes_the_top_or_the_base(ctest_t *test) {
    reset();
    change(1, "home");
    change(0, "orders");
    change(1, "orders/2");
    CHECK(test, back_sends("home"));
    CHECK(test, !input_route_back(&routes, &inbox, 7));
}

static void a_full_stack_drops_the_oldest(ctest_t *test) {
    reset();
    char text[2] = {0, 0};
    for (uint32_t index = 0; index < input_route_depth + 2u; index++) {
        text[0] = (char)('a' + index);
        change(0, text);
    }
    CHECK_EQ_U64(test, routes.count, input_route_depth);
    for (uint32_t index = input_route_depth + 1u; index > 2; index--) {
        text[0] = (char)('a' + index - 1u);
        CHECK(test, back_sends(text));
    }
    CHECK(test, back_sends("b"));
    CHECK(test, !input_route_back(&routes, &inbox, 7));
}

static void a_long_route_is_cut_to_the_slot(ctest_t *test) {
    reset();
    char text[input_route_bytes + 9];
    memset(text, 'r', sizeof text - 1u);
    text[sizeof text - 1u] = 0;
    change(0, text);
    CHECK_EQ_U64(test, routes.lengths[0], input_route_bytes);
}

static void a_pop_from_the_core_drops_the_top_without_a_record(ctest_t *test) {
    reset();
    change(input_route_push, "orders");
    change(input_route_push, "orders/7");
    change(input_route_pop, "");
    CHECK(test, back_sends(""));
    change(input_route_pop, "");
    CHECK(test, !input_route_back(&routes, &inbox, 7));
}

CTEST_SUITE("routes", {"back_pops_to_the_route_before", back_pops_to_the_route_before},
            {"a_pop_from_the_core_drops_the_top_without_a_record", a_pop_from_the_core_drops_the_top_without_a_record},
            {"replace_changes_the_top_or_the_base", replace_changes_the_top_or_the_base},
            {"a_full_stack_drops_the_oldest", a_full_stack_drops_the_oldest}, {"a_long_route_is_cut_to_the_slot", a_long_route_is_cut_to_the_slot})
