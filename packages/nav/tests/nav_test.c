#include "ctest/ctest.h"
#include "packages/nav/nav.h"
#include "packages/nav/src/catalog.h"
#include "packages/shared/tests/scene.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    nav_slot = 1,
    nav_components = 7,
    buffer_bytes = 256
};

static const char nav_id[] = "io.github.simplesoftwareorg.jui.nav.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = nav_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, nav_id, (uint32_t)strlen(nav_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = nav_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, nav_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_nav_to_its_catalog(ctest_t *test) {
    announce(nav_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, nav_package()), jui_package_ok);
    CHECK(test, engine.packages[nav_slot] == nav_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(nav_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, nav_package()), jui_package_catalog);
    CHECK(test, engine.packages[nav_slot] == 0);
}

static bool host_said(uint32_t how, const char *route) {
    JuiRouteChange change;
    return scene_route_changed(&change) && change.how == how && change.text.length == strlen(route) &&
           memcmp(change.text.bytes, route, change.text.length) == 0;
}

static void only_a_deeper_route_is_a_new_step_of_the_host(ctest_t *test) {
    static const char *const below[] = {"home", "orders"};
    JuiRouteChange change;
    scene_open(nav_package(), nav_nav_host);
    scene_bound(nav_nav_host_route, "/nav/route");
    scene_data_text("/nav/route", "home");
    CHECK(test, host_said(sdk_route_replace, "home"));
    scene_data_texts("/nav/stack", below, 1);
    scene_data_text("/nav/route", "orders");
    CHECK(test, host_said(sdk_route_push, "orders"));
    CHECK(test, !scene_route_changed(&change));
    scene_data_text("/nav/route", "stock");
    CHECK(test, host_said(sdk_route_replace, "stock"));
    scene_data_texts("/nav/stack", below, 2);
    scene_data_text("/nav/route", "staff");
    CHECK(test, host_said(sdk_route_push, "staff"));
    scene_data_texts("/nav/stack", below, 1);
    scene_data_text("/nav/route", "orders");
    CHECK(test, host_said(sdk_route_replace, "orders"));
}

CTEST_SUITE("nav",
            { "only_a_deeper_route_is_a_new_step_of_the_host", only_a_deeper_route_is_a_new_step_of_the_host },
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_nav_to_its_catalog", the_core_binds_nav_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused })
