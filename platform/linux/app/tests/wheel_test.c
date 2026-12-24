#include "ctest/ctest.h"
#include "platform/linux/app/src/app.h"
#include "platform/linux/app/src/wheel.h"

static const struct wayland_size window = {.width = 1024, .height = 688};

static struct wayland_input move;
static struct wayland_input scroll;

static bool turn(const char *argument) {
    return app_wheel_inputs(argument, window, &move, &scroll);
}

static void without_a_place_the_wheel_turns_at_the_middle(ctest_t *test) {
    CHECK(test, turn("-3"));
    CHECK_EQ_U64(test, move.kind, wayland_input_move);
    CHECK_EQ_U64(test, scroll.kind, wayland_input_scroll);
    CHECK_EQ_U64(test, move.across, 512 * app_subpixel);
    CHECK_EQ_U64(test, scroll.down, 344 * app_subpixel);
    CHECK_EQ_I64(test, scroll.caret, -3 * 640);
}

static void a_place_is_where_the_pointer_goes(ctest_t *test) {
    CHECK(test, turn("2 750 600"));
    CHECK_EQ_U64(test, move.across, 750 * app_subpixel);
    CHECK_EQ_U64(test, move.down, 600 * app_subpixel);
    CHECK_EQ_U64(test, scroll.across, 750 * app_subpixel);
    CHECK_EQ_U64(test, scroll.down, 600 * app_subpixel);
    CHECK_EQ_I64(test, scroll.caret, 2 * 640);
}

static void the_edges_of_the_window_are_places(ctest_t *test) {
    CHECK(test, turn("100 0 0"));
    CHECK(test, turn("-100 1023 687"));
}

static void anything_else_is_refused(ctest_t *test) {
    static const char *const wrong[] = {"",      "0",        "101",      "-101",     "1 750",   "1 750 600 7", "1 750 600x",
                                        "1x",    "1 1024 0", "1 0 688",  "1 -1 0",   "1 0 -1",  "x 750 600",   "1 x 600"};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK(test, !turn(wrong[index]));
    }
}

CTEST_SUITE("wheel", {"without_a_place_the_wheel_turns_at_the_middle", without_a_place_the_wheel_turns_at_the_middle},
            {"a_place_is_where_the_pointer_goes", a_place_is_where_the_pointer_goes},
            {"the_edges_of_the_window_are_places", the_edges_of_the_window_are_places},
            {"anything_else_is_refused", anything_else_is_refused})
