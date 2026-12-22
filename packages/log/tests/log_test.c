#include "ctest/ctest.h"
#include "packages/log/log.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    log_slot = 1,
    log_components = 1,
    buffer_bytes = 256
};

static const char log_id[] = "io.github.simplesoftwareorg.jui.log.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = log_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, log_id, (uint32_t)strlen(log_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_the_view(ctest_t *test) {
    const SdkPackage *package = log_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, log_components);
    CHECK(test, package->components[0].measure != 0 && package->components[0].paint != 0 && package->components[0].event != 0);
    CHECK_EQ_U64(test, package->function_count, 0);
}

static void the_core_binds_log_to_its_catalog(ctest_t *test) {
    announce(log_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, log_package()), jui_package_ok);
    CHECK(test, engine.packages[log_slot] == log_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(log_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, log_package()), jui_package_catalog);
    CHECK(test, engine.packages[log_slot] == 0);
}

CTEST_SUITE("log",
            { "the_descriptor_has_the_view", the_descriptor_has_the_view },
            { "the_core_binds_log_to_its_catalog", the_core_binds_log_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused })
