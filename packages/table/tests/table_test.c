#include "ctest/ctest.h"
#include "packages/table/table.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    table_slot = 1,
    table_components = 6,
    buffer_bytes = 256
};

static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint16_t order[table_sort_cap];

static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = table_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, table_id, (uint32_t)strlen(table_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = table_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, table_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}

static void the_core_binds_table_to_its_catalog(ctest_t *test) {
    announce(table_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, table_package()), jui_package_ok);
    CHECK(test, engine.packages[table_slot] == table_package());
}

static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(table_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, table_package()), jui_package_catalog);
    CHECK(test, engine.packages[table_slot] == 0);
}

static void fixed_point_figures_need_no_floats(ctest_t *test) {
    uint8_t text[table_fixed_bytes];
    uint32_t length = table_format_fixed(123456789, 2, text, table_fixed_bytes);
    CHECK_EQ_MEM(test, text, length, "1,234,567.89", 12);
    length = table_format_fixed(-5, 2, text, table_fixed_bytes);
    CHECK_EQ_MEM(test, text, length, "-0.05", 5);
    length = table_format_fixed(0, 0, text, table_fixed_bytes);
    CHECK_EQ_MEM(test, text, length, "0", 1);
    length = table_format_fixed(INT64_MIN, 0, text, table_fixed_bytes);
    CHECK_EQ_MEM(test, text, length, "-9,223,372,036,854,775,808", 26);
    CHECK_EQ_U64(test, table_format_fixed(1000, 0, text, 4), 0);
}

static void csv_fields_quote_what_they_must(ctest_t *test) {
    uint8_t out[buffer_bytes];
    const uint8_t plain[] = "Sofia";
    const uint8_t tricky[] = "say \"hi\", twice";
    CHECK_EQ_U64(test, table_csv_field(plain, 5, out, buffer_bytes), 5);
    CHECK_EQ_MEM(test, out, 5, "Sofia", 5);
    uint32_t length = table_csv_field(tricky, 15, out, buffer_bytes);
    CHECK_EQ_MEM(test, out, length, "\"say \"\"hi\"\", twice\"", 19);
    CHECK_EQ_U64(test, table_csv_field(tricky, 15, out, 4), 19);
}

static void sorting_is_stable_both_ways(ctest_t *test) {
    const int64_t keys[] = {3, 1, 2, 1, 3};
    const uint16_t rising[] = {1, 3, 2, 0, 4};
    const uint16_t falling[] = {0, 4, 2, 1, 3};
    table_sort(keys, order, 5, false);
    CHECK_EQ_MEM(test, order, sizeof rising, rising, sizeof rising);
    table_sort(keys, order, 5, true);
    CHECK_EQ_MEM(test, order, sizeof falling, falling, sizeof falling);
}

static void number_filters_compare(ctest_t *test) {
    CHECK(test, table_number_passes(5, 1, 5) && !table_number_passes(4, 1, 5));
    CHECK(test, table_number_passes(5, 2, 5) && !table_number_passes(4, 2, 5));
    CHECK(test, table_number_passes(4, 3, 5) && !table_number_passes(6, 3, 5));
    CHECK(test, !table_number_passes(5, 0, 5));
}

CTEST_SUITE("table",
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_table_to_its_catalog", the_core_binds_table_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "fixed_point_figures_need_no_floats", fixed_point_figures_need_no_floats },
            { "csv_fields_quote_what_they_must", csv_fields_quote_what_they_must },
            { "sorting_is_stable_both_ways", sorting_is_stable_both_ways },
            { "number_filters_compare", number_filters_compare })
