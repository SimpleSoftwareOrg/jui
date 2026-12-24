#include "ctest/ctest.h"
#include "packages/mark/src/catalog.h"
#include "packages/mark/mark.h"
#include "packages/shared/tests/scene.h"

static void it_draws_its_label_and_nothing_else(ctest_t *test) {
    scene_open(mark_package(), mark_mark_layer);
    scene_text(mark_mark_layer_label, "Needs you");
    CHECK(test, scene_draws_only("Needs you"));
}

static void what_is_inside_it_is_drawn_below_its_label(ctest_t *test) {
    static const char *const words[] = {"Needs you", "Costs"};
    scene_open(mark_package(), mark_mark_layer);
    scene_text(mark_mark_layer_label, words[0]);
    scene_holds("child", words + 1, sizeof words / sizeof words[0] - 1);
    CHECK(test, scene_draws(words, sizeof words / sizeof words[0]));
}

CTEST_SUITE("mark_layer",
            { "it_draws_its_label_and_nothing_else", it_draws_its_label_and_nothing_else },
            { "what_is_inside_it_is_drawn_below_its_label", what_is_inside_it_is_drawn_below_its_label })
