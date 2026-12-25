#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "platform/native/apps/apps.h"
#include "protocol/catalogs/catalogs.h"

static void the_app_links_basic_first(ctest_t *test) {
    JuiBytes basic = {(const uint8_t *)jui_basic_catalog_id, (uint32_t)strlen(jui_basic_catalog_id)};
    const PackagesEntry *entry = packages_find(&packages_of_app, basic);
    CHECK(test, entry == &packages_of_app.entries[0]);
    CHECK(test, entry != NULL && entry->package == NULL);
}

static void basic_names_match_the_package(ctest_t *test) {
    static PackagesProtocol linked;
    const PackagesEntry *entry = &packages_of_app.entries[0];
    CHECK(test, packages_protocol(&packages_of_app, &linked));
    CHECK_EQ_U64(test, entry->type_count, jui_basic_kind_count);
    for (uint32_t type = 0; type < jui_basic_kind_count && type < entry->type_count; type++) {
        CHECK_EQ_STR(test, linked.names[type], jui_basic_names_text + jui_basic_types[type].name);
    }
}

static void check_package(ctest_t *test, const PackagesEntry *entry) {
    const ProtocolCatalog *catalog = entry->catalog;
    CHECK(test, entry->package != NULL && catalog != NULL);
    CHECK_EQ_STR(test, catalog != NULL ? catalog->catalog_id : "", entry->catalog_id != NULL ? entry->catalog_id : (catalog != NULL ? catalog->catalog_id : ""));
    CHECK_EQ_U64(test, entry->type_count, catalog != NULL ? catalog->type_count : 0);
    for (uint32_t type = 0; entry->type_names != NULL && catalog != NULL && type < entry->type_count && type < catalog->type_count; type++) {
        CHECK_EQ_STR(test, entry->type_names[type], catalog->strings + catalog->types[type].name);
    }
}

static void packages_match_their_catalogs(ctest_t *test) {
    CHECK(test, packages_of_app.count >= 2);
    for (uint32_t i = 1; i < packages_of_app.count; i++) {
        check_package(test, &packages_of_app.entries[i]);
    }
}

static void the_protocol_takes_every_catalog(ctest_t *test) {
    static PackagesProtocol linked;
    CHECK(test, packages_protocol(&packages_of_app, &linked));
    CHECK_EQ_U64(test, linked.config.catalog_count, packages_of_app.count);
}

CTEST_SUITE("apps", {"the_app_links_basic_first", the_app_links_basic_first}, {"basic_names_match_the_package", basic_names_match_the_package},
            {"packages_match_their_catalogs", packages_match_their_catalogs}, {"the_protocol_takes_every_catalog", the_protocol_takes_every_catalog})
