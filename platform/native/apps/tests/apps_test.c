#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "platform/native/packages/packages.h"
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

static void check_package(ctest_t *test, uint32_t index, const PackagesProtocol *linked, uint32_t offset) {
    const PackagesEntry *entry = &packages_of_app.entries[index];
    const ProtocolCatalog *catalog = entry->catalog;
    CHECK(test, entry->package != NULL && catalog != NULL);
    if (catalog == NULL) {
        return;
    }
    JuiBytes catalog_id = {(const uint8_t *)catalog->catalog_id, (uint32_t)strlen(catalog->catalog_id)};
    CHECK(test, packages_find(&packages_of_app, catalog_id) == entry);
    if (entry->catalog_id != NULL) {
        CHECK_EQ_STR(test, catalog->catalog_id, entry->catalog_id);
    }
    CHECK_EQ_STR(test, catalog->catalog_id, linked->catalogs[index].catalog_id);
    CHECK_EQ_U64(test, entry->type_count, catalog->type_count);
    for (uint32_t type = 0; type < entry->type_count && type < catalog->type_count; type++) {
        CHECK_EQ_STR(test, linked->names[offset + type], catalog->strings + catalog->types[type].name);
    }
}

static void packages_match_their_catalogs(ctest_t *test) {
    static PackagesProtocol linked;
    bool ready = packages_protocol(&packages_of_app, &linked);
    CHECK(test, ready);
    CHECK(test, packages_of_app.count >= 2);
    if (!ready) {
        return;
    }
    uint32_t offset = packages_of_app.entries[0].type_count;
    for (uint32_t i = 1; i < packages_of_app.count; i++) {
        check_package(test, i, &linked, offset);
        offset += packages_of_app.entries[i].type_count;
    }
}

static void the_protocol_takes_every_catalog(ctest_t *test) {
    static PackagesProtocol linked;
    CHECK(test, packages_protocol(&packages_of_app, &linked));
    CHECK_EQ_U64(test, linked.config.catalog_count, packages_of_app.count);
}

CTEST_SUITE("apps", {"the_app_links_basic_first", the_app_links_basic_first}, {"basic_names_match_the_package", basic_names_match_the_package},
            {"packages_match_their_catalogs", packages_match_their_catalogs}, {"the_protocol_takes_every_catalog", the_protocol_takes_every_catalog})
