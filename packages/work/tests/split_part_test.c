#include "ctest/ctest.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "packages/shared/tests/scene.h"

static void it_draws_nothing_itself(ctest_t *test) {
    static const char *const no_words[] = {0};
    scene_open(work_package(), work_split_part);
    scene_text(work_split_part_text, "Venue");
    scene_number(work_split_part_length, 1000);
    SdkNode node = scene_node();
    CHECK(test, node != sdk_node_none);
    SdkSize measured = work_package()->components[work_split_part].measure(node, sdk_size(200, 200));
    CHECK_EQ_U64(test, sdk_width(measured), 0);
    CHECK_EQ_U64(test, sdk_height(measured), 0);
    CHECK(test, scene_draws(no_words, 0));
}

CTEST_SUITE("split_part", { "it_draws_nothing_itself", it_draws_nothing_itself })
