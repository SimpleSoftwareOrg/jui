#include <string.h>

#include "core/sdk/sdk.h"
#include "ctest/ctest.h"
#include "platform/linux/app/src/reach.h"

enum { head_words = 13, name_words = 2, name_bytes = 8, root = 1, patch = 11, front = 12, side = 40 };

typedef struct {
    uint32_t identity;
    uint32_t parent;
    uint32_t role;
    uint32_t flags;
    uint32_t extent;
    const char *name;
} Shown;

static AccessTree tree;
static uint32_t top = 20;
static bool answer_reaches;
static bool answer_pressed;
static int32_t asked_across;
static int32_t asked_down;

static bool reaches(uint32_t identity) {
    return identity != 0 && answer_reaches;
}

static bool pressed(uint32_t identity, int32_t across, int32_t down) {
    asked_across = across;
    asked_down = down;
    return identity == patch && answer_pressed;
}

static void add(const Shown *node) {
    uint32_t words[head_words + name_words] = {1, node->identity, node->parent, node->identity, node->role, node->flags, 10, top, node->extent, node->extent};
    words[10] = (uint32_t)strlen(node->name);
    char name[name_bytes] = {0};
    memcpy(name, node->name, words[10]);
    memcpy(words + head_words, name, sizeof name);
    (void)access_apply(&tree, (const uint8_t *)words, (uint32_t)sizeof words);
}

static void screen(uint32_t flags, uint32_t extent) {
    access_reset(&tree);
    add(&(Shown){root, 0, sdk_role_group, 0, side, "Page"});
    add(&(Shown){patch, root, sdk_role_button, flags, extent, "Patch"});
    answer_reaches = true;
    answer_pressed = true;
}

static enum app_reach look(void) {
    static const AppReachAsk ask = {reaches, pressed};
    return app_reach_of(&tree, "Patch", &ask);
}

static void a_control_that_takes_the_press_at_its_middle_is_ready(ctest_t *test) {
    screen(0, side);
    CHECK_EQ_U64(test, look(), app_reach_ready);
    CHECK_EQ_I64(test, asked_across, 30);
    CHECK_EQ_I64(test, asked_down, 40);
}

static void a_disabled_control_is_named_as_that_until_it_is_enabled(ctest_t *test) {
    screen(sdk_a11y_disabled, side);
    CHECK_EQ_U64(test, look(), app_reach_disabled);
    answer_reaches = false;
    CHECK_EQ_U64(test, look(), app_reach_disabled);
    CHECK(test, strcmp(app_reach_why(look()), "is there but disabled") == 0);
    screen(0, side);
    CHECK_EQ_U64(test, look(), app_reach_ready);
}

static void a_control_in_a_disabled_group_is_disabled(ctest_t *test) {
    screen(0, side);
    add(&(Shown){root, 0, sdk_role_group, sdk_a11y_disabled, side, "Page"});
    answer_reaches = false;
    CHECK_EQ_U64(test, look(), app_reach_disabled);
}

static void a_control_under_a_dialog_is_covered_and_one_in_it_is_not(ctest_t *test) {
    screen(0, side);
    add(&(Shown){front, root, sdk_role_dialog, 0, side, "Pay"});
    answer_reaches = false;
    CHECK_EQ_U64(test, look(), app_reach_covered);
    add(&(Shown){patch, front, sdk_role_button, 0, side, "Patch"});
    CHECK_EQ_U64(test, look(), app_reach_inert);
    answer_reaches = true;
    CHECK_EQ_U64(test, look(), app_reach_ready);
}

static void a_control_whose_middle_goes_to_something_else_is_covered(ctest_t *test) {
    screen(0, side);
    answer_pressed = false;
    CHECK_EQ_U64(test, look(), app_reach_covered);
}

static void what_is_not_there_out_of_view_or_plain_text_is_named(ctest_t *test) {
    screen(0, 0);
    CHECK_EQ_U64(test, look(), app_reach_unseen);
    screen(0, side);
    answer_reaches = false;
    CHECK_EQ_U64(test, look(), app_reach_inert);
    access_reset(&tree);
    CHECK_EQ_U64(test, look(), app_reach_missing);
}

static bool rested(AppReachRest *rest, uint64_t now) {
    return app_reach_rested(rest, access_named(&tree, "Patch", false), look(), now);
}

static void a_tap_waits_until_the_control_was_ready_for_a_while(ctest_t *test) {
    AppReachRest rest = {0};
    screen(0, side);
    CHECK(test, !rested(&rest, 1000));
    CHECK(test, !rested(&rest, 1000 + app_reach_rest_micros - 1));
    CHECK(test, rested(&rest, 1000 + app_reach_rest_micros));
}

static void a_control_that_changes_in_between_starts_the_wait_anew(ctest_t *test) {
    AppReachRest rest = {0};
    screen(0, side);
    CHECK(test, !rested(&rest, 1000));
    answer_reaches = false;
    CHECK(test, !rested(&rest, 2000));
    answer_reaches = true;
    CHECK(test, !rested(&rest, 3000 + app_reach_rest_micros));
    top = 60;
    screen(0, side);
    CHECK(test, !rested(&rest, 3000 + 2 * app_reach_rest_micros));
    CHECK(test, rested(&rest, 3000 + 3 * app_reach_rest_micros));
    top = 20;
}

CTEST_SUITE("linux_app_reach", {"a_control_that_takes_the_press_at_its_middle_is_ready", a_control_that_takes_the_press_at_its_middle_is_ready},
            {"a_disabled_control_is_named_as_that_until_it_is_enabled", a_disabled_control_is_named_as_that_until_it_is_enabled},
            {"a_control_in_a_disabled_group_is_disabled", a_control_in_a_disabled_group_is_disabled},
            {"a_control_under_a_dialog_is_covered_and_one_in_it_is_not", a_control_under_a_dialog_is_covered_and_one_in_it_is_not},
            {"a_control_whose_middle_goes_to_something_else_is_covered", a_control_whose_middle_goes_to_something_else_is_covered},
            {"what_is_not_there_out_of_view_or_plain_text_is_named", what_is_not_there_out_of_view_or_plain_text_is_named},
            {"a_tap_waits_until_the_control_was_ready_for_a_while", a_tap_waits_until_the_control_was_ready_for_a_while},
            {"a_control_that_changes_in_between_starts_the_wait_anew", a_control_that_changes_in_between_starts_the_wait_anew})
