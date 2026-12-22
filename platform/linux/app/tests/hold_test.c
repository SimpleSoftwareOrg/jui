#include <string.h>

#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "platform/linux/app/src/hold.h"
#include "records/records.h"

enum { raw_words = 13, field = 11, other = 12, second = 1000000 };

static AccessTree tree;
static AppHold hold;

static void add(uint32_t identity, uint32_t flags) {
    uint32_t words[raw_words] = {1, identity, 0, identity, sdk_role_textbox, flags, 10, 20, 100, 40, 0, 0, 0};
    (void)access_apply(&tree, (const uint8_t *)words, (uint32_t)sizeof words);
}

static void screen(uint32_t field_flags, uint32_t other_flags) {
    access_reset(&tree);
    add(field, field_flags);
    add(other, other_flags);
    memset(&hold, 0, sizeof hold);
}

static bool take(uint32_t action, uint32_t identity) {
    AtspiRequest request = {action, identity, "secret", 6, 6};
    return app_hold_take(&hold, &request, &tree, 0);
}

static void a_covered_field_is_never_typed_into(ctest_t *test) {
    screen(0, sdk_a11y_focused);
    CHECK(test, take(records_a11y_set_value, field));
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, 1), app_hold_wait);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, second - 1), app_hold_wait);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, second), app_hold_free);
    CHECK_EQ_U64(test, hold.length, 0);
    CHECK_EQ_U64(test, hold.text[0], 0);
}

static void text_waits_for_the_focus_and_a_current_tree(ctest_t *test) {
    screen(sdk_a11y_focused, 0);
    CHECK(test, !take(records_a11y_set_value, field));
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, false, 1), app_hold_wait);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, 2), app_hold_type);
    CHECK(test, hold.length == 6 && memcmp(hold.text, "secret", 6) == 0);
    app_hold_typed(&hold, 2);
    CHECK_EQ_U64(test, hold.text[0], 0);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, false, 3), app_hold_wait);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, 4), app_hold_free);
}

static void a_field_that_became_read_only_is_not_typed_into(ctest_t *test) {
    screen(sdk_a11y_focused | sdk_a11y_read_only, 0);
    (void)take(records_a11y_set_value, field);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, 1), app_hold_wait);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, second), app_hold_free);
}

static void a_press_holds_until_the_tree_is_current(ctest_t *test) {
    screen(0, 0);
    CHECK(test, take(records_a11y_activate, field));
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, false, 1), app_hold_wait);
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, true, 2), app_hold_free);
}

static void other_requests_and_unknown_nodes_hold_nothing(ctest_t *test) {
    screen(0, 0);
    CHECK(test, !take(records_a11y_focus, field));
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, false, 1), app_hold_free);
    CHECK(test, !take(records_a11y_set_value, other + 1));
    CHECK_EQ_U64(test, app_hold_next(&hold, &tree, false, 1), app_hold_free);
}

CTEST_SUITE("linux_app_hold", {"a_covered_field_is_never_typed_into", a_covered_field_is_never_typed_into},
            {"text_waits_for_the_focus_and_a_current_tree", text_waits_for_the_focus_and_a_current_tree},
            {"a_field_that_became_read_only_is_not_typed_into", a_field_that_became_read_only_is_not_typed_into},
            {"a_press_holds_until_the_tree_is_current", a_press_holds_until_the_tree_is_current},
            {"other_requests_and_unknown_nodes_hold_nothing", other_requests_and_unknown_nodes_hold_nothing})
