#include "ctest/ctest.h"
#include "packages/mark/src/catalog.h"
#include "packages/mark/mark.h"
#include "packages/shared/tests/scene.h"

static void it_draws_its_label_and_nothing_else(ctest_t *test) {
    scene_open(mark_package(), mark_mark_layer);
    scene_text(mark_mark_layer_label, "Needs you");
    CHECK(test, scene_draws_only("Needs you"));
}

CTEST_SUITE("mark_layer", { "it_draws_its_label_and_nothing_else", it_draws_its_label_and_nothing_else })
