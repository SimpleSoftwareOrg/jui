#include "ctest/ctest.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "packages/shared/tests/scene.h"

static void it_draws_its_label_and_nothing_else(ctest_t *test) {
    scene_open(work_package(), work_move_list);
    scene_text(work_move_list_label, "Needs you");
    CHECK(test, scene_draws_only("Needs you"));
}

CTEST_SUITE("move_list", { "it_draws_its_label_and_nothing_else", it_draws_its_label_and_nothing_else })
