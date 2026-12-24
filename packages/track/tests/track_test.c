#include "ctest/ctest.h"
#include "packages/track/src/catalog.h"
#include "packages/track/track.h"
#include "packages/shared/tests/scene.h"

static void the_core_binds_track_to_its_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, track_package()->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, track_package()->component_count, track_kind_count);
    CHECK_EQ_U64(test, scene_register(track_package(), track_package()->catalog_hash), jui_package_ok);
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, scene_register(track_package(), track_package()->catalog_hash + 1), jui_package_catalog);
}

CTEST_SUITE("track",
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "the_core_binds_track_to_its_catalog", the_core_binds_track_to_its_catalog })
