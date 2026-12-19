#include "ctest/ctest.h"
#include "packages/overlay/overlay.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    overlay_slot = 1,
    overlay_components = 8,
    buffer_bytes = 256
};

static const char overlay_id[] = "io.github.simplesoftwareorg.jui.overlay.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = overlay_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, overlay_id, (uint32_t)strlen(overlay_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = overlay_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, overlay_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_overlay_to_its_catalog(ctest_t *test) {
    announce(overlay_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, overlay_package()), jui_package_ok);
    CHECK(test, engine.packages[overlay_slot] == overlay_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(overlay_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, overlay_package()), jui_package_catalog);
    CHECK(test, engine.packages[overlay_slot] == 0);
}

CTEST_SUITE("overlay",
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_overlay_to_its_catalog", the_core_binds_overlay_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused })
