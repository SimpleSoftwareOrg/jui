#include "ctest/ctest.h"
#include "platform/linux/app/src/over.h"

static void page_bar_bar_page_leaves_once(ctest_t *test) {
    struct app_over over = {0};
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_left);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
}

static void drag_from_page_stays_until_release(ctest_t *test) {
    struct app_over over = {0};
    CHECK_EQ_U64(test, app_over_step(&over, true, true, true), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, false, true, false), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_left);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_frame);
}

static void press_on_bar_is_never_the_pages(ctest_t *test) {
    struct app_over over = {0};
    CHECK_EQ_U64(test, app_over_step(&over, false, true, true), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, true, false), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, false, true, true), app_over_left);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, true, false), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
}

static void leave_clears_inside_and_bar_press(ctest_t *test) {
    struct app_over over = {0};
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
    app_over_leave(&over);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, false, true, true), app_over_frame);
    app_over_leave(&over);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
}

static void non_left_button_does_not_hold(ctest_t *test) {
    struct app_over over = {0};
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, true), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_left);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, true), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
}

static void missed_release_keeps_current_owner(ctest_t *test) {
    struct app_over over = {0};
    CHECK_EQ_U64(test, app_over_step(&over, true, true, true), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, false, true, true), app_over_page);
    CHECK_EQ_U64(test, app_over_step(&over, true, false, false), app_over_page);
    over = (struct app_over){0};
    CHECK_EQ_U64(test, app_over_step(&over, false, true, true), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, true, true, true), app_over_frame);
    CHECK_EQ_U64(test, app_over_step(&over, false, false, false), app_over_frame);
}

CTEST_SUITE("over", {"page_bar_bar_page_leaves_once", page_bar_bar_page_leaves_once},
            {"drag_from_page_stays_until_release", drag_from_page_stays_until_release},
            {"press_on_bar_is_never_the_pages", press_on_bar_is_never_the_pages},
            {"leave_clears_inside_and_bar_press", leave_clears_inside_and_bar_press},
            {"non_left_button_does_not_hold", non_left_button_does_not_hold},
            {"missed_release_keeps_current_owner", missed_release_keeps_current_owner})
