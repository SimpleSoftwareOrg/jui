#include "ctest/ctest.h"
#include "packages/mark/src/catalog.h"
#include "packages/mark/mark.h"
#include "packages/shared/tests/scene.h"

static void it_draws_its_label_and_nothing_else(ctest_t *test) {
    scene_open(mark_package(), mark_compare);
    scene_text(mark_compare_label, "Needs you");
    CHECK(test, scene_draws_only("Needs you"));
}

CTEST_SUITE("compare", { "it_draws_its_label_and_nothing_else", it_draws_its_label_and_nothing_else })
