#include "ctest/ctest.h"
#include "packages/edit/edit.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    edit_slot = 1,
    edit_components = 1,
    edit_functions = 2,
    buffer_bytes = 256
};

static const char edit_id[] = "io.github.simplesoftwareorg.jui.edit.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = edit_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, edit_id, (uint32_t)strlen(edit_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_the_button_and_both_functions(ctest_t *test) {
    const SdkPackage *package = edit_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, edit_components);
    CHECK(test, package->components[0].measure != 0 && package->components[0].paint != 0);
    CHECK_EQ_U64(test, package->function_count, edit_functions);
    CHECK(test, strcmp(package->texts[package->functions[0].name], "undo") == 0);
    CHECK(test, strcmp(package->texts[package->functions[1].name], "redo") == 0);
}

static void the_core_binds_edit_to_its_catalog(ctest_t *test) {
    announce(edit_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, edit_package()), jui_package_ok);
    CHECK(test, engine.packages[edit_slot] == edit_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(edit_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, edit_package()), jui_package_catalog);
    CHECK(test, engine.packages[edit_slot] == 0);
}

CTEST_SUITE("edit",
            { "the_descriptor_has_the_button_and_both_functions", the_descriptor_has_the_button_and_both_functions },
            { "the_core_binds_edit_to_its_catalog", the_core_binds_edit_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused })
