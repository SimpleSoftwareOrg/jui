#include "ctest/ctest.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "packages/shared/shared.h"
#include "packages/shared/tests/scene.h"

static void the_core_binds_work_to_its_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, work_package()->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, work_package()->component_count, work_kind_count);
    CHECK_EQ_U64(test, scene_register(work_package(), work_package()->catalog_hash), jui_package_ok);
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, scene_register(work_package(), work_package()->catalog_hash + 1), jui_package_catalog);
}

static void the_words_of_the_catalog_are_those_of_the_code(ctest_t *test) {
    CHECK_EQ_U64(test, work_badge_tone_quiet, shared_tone_quiet);
    CHECK_EQ_U64(test, work_badge_tone_accent, shared_tone_accent);
    CHECK_EQ_U64(test, work_badge_tone_success, shared_tone_success);
    CHECK_EQ_U64(test, work_badge_tone_warning, shared_tone_warning);
    CHECK_EQ_U64(test, work_badge_tone_error, shared_tone_error);
    CHECK_EQ_U64(test, work_state_row_sign_none, shared_sign_none + 1);
    CHECK_EQ_U64(test, work_state_row_sign_failed, shared_sign_failed + 1);
    CHECK_EQ_U64(test, work_state_row_sign_item, shared_sign_item + 1);
}

CTEST_SUITE("work",
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "the_core_binds_work_to_its_catalog", the_core_binds_work_to_its_catalog },
            { "the_words_of_the_catalog_are_those_of_the_code", the_words_of_the_catalog_are_those_of_the_code })
