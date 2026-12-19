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

static TableBytes bytes_of(const char *text) {
    TableBytes bytes = {(const uint8_t *)text, (uint32_t)strlen(text)};
    return bytes;
}

static void sort_clauses_read_fields_and_directions(ctest_t *test) {
    TableClause clauses[table_clause_cap];
    TableBytes text = bytes_of("price:desc,bad,name:asc,:asc,sold:up");
    CHECK_EQ_U64(test, table_sort_clauses(text, clauses, table_clause_cap), 2);
    CHECK_EQ_MEM(test, text.bytes + clauses[0].start, clauses[0].length, "price", 5);
    CHECK_EQ_U64(test, clauses[0].mark, table_sort_down);
    CHECK_EQ_MEM(test, text.bytes + clauses[1].start, clauses[1].length, "name", 4);
    CHECK_EQ_U64(test, clauses[1].mark, table_sort_up);
    CHECK_EQ_U64(test, table_sort_state(text, bytes_of("name")), table_sort_up);
    CHECK_EQ_U64(test, table_sort_state(text, bytes_of("sold")), table_sort_none);
}

static void filter_clauses_keep_colons_in_values(ctest_t *test) {
    TableClause clauses[table_clause_cap];
    TableBytes text = bytes_of("price:ge:250,name:contains:esp,at:eq:12:30,x:near:1");
    CHECK_EQ_U64(test, table_filter_clauses(text, clauses, table_clause_cap), 3);
    CHECK_EQ_U64(test, clauses[0].mark, table_filter_at_least);
    CHECK_EQ_MEM(test, text.bytes + clauses[0].value_start, clauses[0].value_length, "250", 3);
    CHECK_EQ_U64(test, clauses[1].mark, table_filter_contains);
    CHECK_EQ_MEM(test, text.bytes + clauses[2].value_start, clauses[2].value_length, "12:30", 5);
}

static uint8_t out[buffer_bytes];

static uint32_t edited(const char *old, const char *field, uint32_t state, bool adds) {
    TableText text = {out, 0, buffer_bytes};
    TableSortEdit edit = {bytes_of(field), state, adds};
    return table_sort_edit(bytes_of(old), edit, &text) ? text.length : buffer_bytes + 1;
}

static void sort_edits_replace_or_add_a_clause(ctest_t *test) {
    uint32_t length = edited("price:desc,name:asc", "sold", table_sort_up, false);
    CHECK_EQ_MEM(test, out, length, "sold:asc", 8);
    length = edited("price:desc,name:asc", "sold", table_sort_down, true);
    CHECK_EQ_MEM(test, out, length, "price:desc,name:asc,sold:desc", 29);
    length = edited("price:desc,name:asc", "price", table_sort_up, true);
    CHECK_EQ_MEM(test, out, length, "price:asc,name:asc", 18);
    length = edited("price:desc,name:asc", "price", table_sort_none, true);
    CHECK_EQ_MEM(test, out, length, "name:asc", 8);
    CHECK_EQ_U64(test, edited("name:asc", "name", table_sort_none, false), 0);
}

static void sort_edits_never_overflow(ctest_t *test) {
    uint8_t small[8];
    TableText text = {small, 0, sizeof small};
    TableSortEdit edit = {bytes_of("quantity"), table_sort_up, false};
    CHECK(test, !table_sort_edit(bytes_of(""), edit, &text));
    CHECK(test, text.length <= sizeof small);
}

static void text_filters_compare_bytes(ctest_t *test) {
    CHECK(test, table_text_passes(bytes_of("Espresso"), table_filter_contains, bytes_of("esp")));
    CHECK(test, !table_text_passes(bytes_of("Latte"), table_filter_contains, bytes_of("esp")));
    CHECK(test, table_text_passes(bytes_of("2026-12-02"), table_filter_at_least, bytes_of("2026-12-02")));
    CHECK(test, !table_text_passes(bytes_of("2026-12-01"), table_filter_at_least, bytes_of("2026-12-02")));
    CHECK(test, table_text_passes(bytes_of("2026-12-01"), table_filter_at_most, bytes_of("2026-12-02")));
    CHECK(test, table_text_passes(bytes_of("eq"), table_filter_equal, bytes_of("eq")));
    CHECK(test, !table_text_passes(bytes_of("Eq"), table_filter_equal, bytes_of("eq")));
}

static int64_t parsed(const char *text, uint32_t precision) {
    int64_t value = 0;
    return table_parse_fixed(bytes_of(text), precision, &value) ? value : INT64_MIN;
}

static void fixed_numbers_parse_without_floats(ctest_t *test) {
    CHECK(test, parsed("2.5", 2) == 250);
    CHECK(test, parsed("-12", 2) == -1200);
    CHECK(test, parsed("300", 0) == 300);
}

static void malformed_numbers_are_refused(ctest_t *test) {
    int64_t value = 0;
    CHECK(test, !table_parse_fixed(bytes_of("2.505"), 2, &value));
    CHECK(test, !table_parse_fixed(bytes_of("12a"), 2, &value));
    CHECK(test, !table_parse_fixed(bytes_of("-"), 2, &value));
    CHECK(test, !table_parse_fixed(bytes_of("1.2.3"), 2, &value));
    CHECK(test, !table_parse_fixed(bytes_of("9999999999999999999"), 0, &value));
}

static void sort_keys_order_text_and_dates(ctest_t *test) {
    CHECK(test, table_text_key(bytes_of("americano")) < table_text_key(bytes_of("Cortado")));
    CHECK(test, table_text_key(bytes_of("Latte")) < table_text_key(bytes_of("Latte macchiato")));
    CHECK(test, table_digits_key(bytes_of("2026-12-01")) == 20261201);
    CHECK(test, table_digits_key(bytes_of("2026-11-30")) < table_digits_key(bytes_of("2026-12-01")));
}

CTEST_SUITE("table",
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_table_to_its_catalog", the_core_binds_table_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "fixed_point_figures_need_no_floats", fixed_point_figures_need_no_floats },
            { "csv_fields_quote_what_they_must", csv_fields_quote_what_they_must },
            { "sorting_is_stable_both_ways", sorting_is_stable_both_ways },
            { "number_filters_compare", number_filters_compare },
            { "sort_clauses_read_fields_and_directions", sort_clauses_read_fields_and_directions },
            { "filter_clauses_keep_colons_in_values", filter_clauses_keep_colons_in_values },
            { "sort_edits_replace_or_add_a_clause", sort_edits_replace_or_add_a_clause },
            { "sort_edits_never_overflow", sort_edits_never_overflow },
            { "text_filters_compare_bytes", text_filters_compare_bytes },
            { "fixed_numbers_parse_without_floats", fixed_numbers_parse_without_floats },
            { "malformed_numbers_are_refused", malformed_numbers_are_refused },
            { "sort_keys_order_text_and_dates", sort_keys_order_text_and_dates })
