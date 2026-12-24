#include "ctest/ctest.h"
#include "packages/code/src/catalog.h"
#include "packages/code/code.h"
#include "packages/shared/tests/scene.h"

static void the_core_binds_code_to_its_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, code_package()->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, code_package()->component_count, code_kind_count);
    CHECK_EQ_U64(test, scene_register(code_package(), code_package()->catalog_hash), jui_package_ok);
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, scene_register(code_package(), code_package()->catalog_hash + 1), jui_package_catalog);
}

CTEST_SUITE("code",
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "the_core_binds_code_to_its_catalog", the_core_binds_code_to_its_catalog })
