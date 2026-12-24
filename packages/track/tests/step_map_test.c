#include "ctest/ctest.h"
#include "packages/track/src/catalog.h"
#include "packages/track/track.h"
#include "packages/shared/tests/scene.h"

static void it_draws_its_label_and_nothing_else(ctest_t *test) {
    scene_open(track_package(), track_step_map);
    scene_text(track_step_map_label, "Needs you");
    CHECK(test, scene_draws_only("Needs you"));
}

CTEST_SUITE("step_map", { "it_draws_its_label_and_nothing_else", it_draws_its_label_and_nothing_else })
