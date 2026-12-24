#include "ctest/ctest.h"
#include "packages/mark/src/catalog.h"
#include "packages/mark/mark.h"
#include "packages/shared/tests/scene.h"

static void the_core_binds_mark_to_its_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, mark_package()->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, mark_package()->component_count, mark_kind_count);
    CHECK_EQ_U64(test, scene_register(mark_package(), mark_package()->catalog_hash), jui_package_ok);
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, scene_register(mark_package(), mark_package()->catalog_hash + 1), jui_package_catalog);
}

CTEST_SUITE("mark",
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "the_core_binds_mark_to_its_catalog", the_core_binds_mark_to_its_catalog })
