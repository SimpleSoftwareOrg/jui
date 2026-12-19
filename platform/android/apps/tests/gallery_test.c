#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "platform/android/packages/packages.h"

static void gallery_links_the_basic_catalog(ctest_t *test) {
    JuiBytes basic = {(const uint8_t *)jui_basic_catalog_id, (uint32_t)strlen(jui_basic_catalog_id)};
    const PackagesEntry *entry = packages_find(&packages_of_app, basic);
    CHECK_EQ_U64(test, packages_of_app.count, 1);
    CHECK(test, entry != NULL);
    CHECK(test, entry != NULL && entry->package == NULL);
}

static void basic_names_match_the_package(ctest_t *test) {
    const PackagesEntry *entry = &packages_of_app.entries[0];
    CHECK_EQ_U64(test, entry->type_count, jui_basic_kind_count);
    for (uint32_t type = 0; type < jui_basic_kind_count && type < entry->type_count; type++) {
        CHECK_EQ_STR(test, entry->type_names[type], jui_basic_types[type].name);
    }
}

CTEST_SUITE("gallery", {"gallery_links_the_basic_catalog", gallery_links_the_basic_catalog},
            {"basic_names_match_the_package", basic_names_match_the_package})
