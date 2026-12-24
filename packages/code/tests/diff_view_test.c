#include "ctest/ctest.h"
#include "packages/code/src/catalog.h"
#include "packages/code/code.h"
#include "packages/shared/tests/scene.h"

static void it_draws_its_label_and_nothing_else(ctest_t *test) {
    scene_open(code_package(), code_diff_view);
    scene_text(code_diff_view_label, "Needs you");
    CHECK(test, scene_draws_only("Needs you"));
}

CTEST_SUITE("diff_view", { "it_draws_its_label_and_nothing_else", it_draws_its_label_and_nothing_else })
