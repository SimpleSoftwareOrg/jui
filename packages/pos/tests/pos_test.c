#include "ctest/ctest.h"
#include "packages/pos/pos.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    pos_slot = 1,
    pos_components = 4,
    buffer_bytes = 256
};

static const char pos_id[] = "io.github.simplesoftwareorg.jui.pos.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = pos_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, pos_id, (uint32_t)strlen(pos_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = pos_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, pos_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_pos_to_its_catalog(ctest_t *test) {
    announce(pos_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, pos_package()), jui_package_ok);
    CHECK(test, engine.packages[pos_slot] == pos_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(pos_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, pos_package()), jui_package_catalog);
    CHECK(test, engine.packages[pos_slot] == 0);
}

static void digits_append_up_to_the_limit(ctest_t *test) {
    CHECK_EQ_U64(test, pos_keypad_apply(0, 6, 999), 1);
    CHECK_EQ_U64(test, pos_keypad_apply(12, 0, 999), 127);
    CHECK_EQ_U64(test, pos_keypad_apply(127, 4, 999), 127);
    CHECK_EQ_U64(test, pos_keypad_apply(99, 2, 999), 999);
    CHECK_EQ_U64(test, pos_keypad_apply(100, 0, 999), 100);
    CHECK_EQ_U64(test, pos_keypad_digit(5, 9, 3), 5);
}

static void double_zero_and_delete(ctest_t *test) {
    CHECK_EQ_U64(test, pos_keypad_apply(12, pos_key_double_zero, 9999), 1200);
    CHECK_EQ_U64(test, pos_keypad_apply(120, pos_key_double_zero, 9999), 120);
    CHECK_EQ_U64(test, pos_keypad_apply(1234, pos_key_delete, 9999), 123);
    CHECK_EQ_U64(test, pos_keypad_apply(0, pos_key_delete, 9999), 0);
    CHECK_EQ_U64(test, pos_keypad_apply(42, pos_key_ok, 9999), 42);
}

static void grids_round_rows_up(ctest_t *test) {
    CHECK_EQ_U64(test, pos_grid_rows(7, 3), 3);
    CHECK_EQ_U64(test, pos_grid_rows(6, 3), 2);
    CHECK_EQ_U64(test, pos_grid_rows(0, 3), 0);
    CHECK_EQ_U64(test, pos_grid_rows(4, 0), 4);
    CHECK_EQ_U64(test, pos_grid_cell(376, 3, 8), 120);
    CHECK_EQ_U64(test, pos_grid_cell(4, 3, 8), 0);
}

CTEST_SUITE("pos",
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_pos_to_its_catalog", the_core_binds_pos_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "digits_append_up_to_the_limit", digits_append_up_to_the_limit },
            { "double_zero_and_delete", double_zero_and_delete },
            { "grids_round_rows_up", grids_round_rows_up })
