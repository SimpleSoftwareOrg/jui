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

static void elapsed_times_read_as_hours_minutes_seconds(ctest_t *test) {
    uint8_t text[table_elapsed_bytes];
    uint32_t length = table_format_elapsed(0, text, table_elapsed_bytes);
    CHECK_EQ_MEM(test, text, length, "0:00:00", 7);
    length = table_format_elapsed(999, text, table_elapsed_bytes);
    CHECK_EQ_MEM(test, text, length, "0:00:00", 7);
    length = table_format_elapsed(125000, text, table_elapsed_bytes);
    CHECK_EQ_MEM(test, text, length, "0:02:05", 7);
    length = table_format_elapsed(3599999, text, table_elapsed_bytes);
    CHECK_EQ_MEM(test, text, length, "0:59:59", 7);
    length = table_format_elapsed(3600000, text, table_elapsed_bytes);
    CHECK_EQ_MEM(test, text, length, "1:00:00", 7);
    length = table_format_elapsed(36000000, text, table_elapsed_bytes);
    CHECK_EQ_MEM(test, text, length, "10:00:00", 8);
    length = table_format_elapsed(UINT32_MAX, text, table_elapsed_bytes);
    CHECK_EQ_MEM(test, text, length, "1193:02:47", 10);
    CHECK_EQ_U64(test, table_format_elapsed(0, text, table_elapsed_bytes - 1), 0);
}

static void csv_fields_quote_what_they_must(ctest_t *test) {
    const char special[] = ",\"\r\n";
    for (uint32_t i = 0; special[i] != 0; i++) {
        CHECK(test, table_csv_special((uint8_t)special[i]));
    }
    CHECK(test, !table_csv_special('a') && !table_csv_special(' ') && !table_csv_special(';'));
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
    CHECK(test, !table_text_passes(bytes_of("\xE3\x81\x82"), table_filter_contains, bytes_of("\xC3\x81")));
    CHECK(test, !table_text_passes(bytes_of("\xF0\x9F\x98\x80"), table_filter_contains, bytes_of("\xD0\x9F")));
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

enum {
    cell_buffer_bytes = 64,
    decimal_base = 10,
    hundred = 100
};

static int64_t text_keys[table_sort_cap];
static uint8_t text_order[table_sort_cap];
static uint8_t first_cell[cell_buffer_bytes];
static uint8_t second_cell[cell_buffer_bytes];
static uint8_t prefixed_rows[table_sort_cap][cell_buffer_bytes];
static TableBytes prefixed_texts[table_sort_cap];

static void sort_text_array(const TableBytes *texts, uint32_t count, bool descending) {
    for (uint32_t i = 0; i < count; i++) {
        text_order[i] = i & UINT8_MAX;
        text_keys[i] = table_text_key(texts[i]);
    }
    TableTextSort sort = {texts, sdk_node_none, sdk_node_none, first_cell, second_cell, cell_buffer_bytes, descending};
    table_sort_texts(text_keys, text_order, count, &sort);
}

static void text_sort_breaks_ties_past_key_bytes(ctest_t *test) {
    const TableBytes texts[] = {
        bytes_of("Invoice 2026-12-01"),
        bytes_of("invoice 2026-11-30"),
        bytes_of("Invoice 2026-11-30"),
        bytes_of("Invoice 2026-12-01")
    };
    const uint8_t rising[] = {1, 2, 0, 3};
    const uint8_t falling[] = {0, 3, 1, 2};
    CHECK(test, table_text_key(texts[0]) == table_text_key(texts[2]));
    CHECK(test, table_text_compare(texts[2], texts[0]) < 0);
    sort_text_array(texts, 4, false);
    CHECK_EQ_MEM(test, text_order, sizeof rising, rising, sizeof rising);
    sort_text_array(texts, 4, true);
    CHECK_EQ_MEM(test, text_order, sizeof falling, falling, sizeof falling);
}

static void text_keys_and_compare_agree_on_overlong_utf8(ctest_t *test) {
    const char overlong[] = "\xF0\x80\x81\xA1\xF0\x80\x81\xA1\xF0\x80\x81\xA1\xF0\x80\x81\xA1\xF0\x80\x81\xA1\xF0\x80\x81\xA1z";
    TableBytes whole = bytes_of(overlong);
    TableBytes capped = {whole.bytes, 24};
    TableBytes other = bytes_of("aaaaaab");
    CHECK(test, table_text_compare(whole, other) > 0);
    CHECK(test, table_text_key(capped) > table_text_key(other));
    CHECK(test, table_text_compare(bytes_of("\xC1\xA1"), bytes_of("a")) != 0);
    CHECK(test, table_text_compare(bytes_of("\xE0\x81\xA1"), bytes_of("a")) != 0);
}

static void text_sort_folds_cyrillic_and_keeps_order(ctest_t *test) {
    const TableBytes words[] = {
        bytes_of("яке"),
        bytes_of("Ябълка"),
        bytes_of("ябълка")
    };
    const uint8_t rising[] = {1, 2, 0};
    const uint8_t falling[] = {0, 1, 2};
    CHECK(test, table_text_compare(bytes_of("Ябълка"), bytes_of("яке")) < 0);
    CHECK(test, table_text_compare(bytes_of("Ѐ"), bytes_of("ѐ")) == 0);
    sort_text_array(words, 3, false);
    CHECK_EQ_MEM(test, text_order, sizeof rising, rising, sizeof rising);
    sort_text_array(words, 3, true);
    CHECK_EQ_MEM(test, text_order, sizeof falling, falling, sizeof falling);
}

static void fill_prefixed_rows(void) {
    const char prefix[] = "Invoice prefix 2026-12-01 row ";
    uint32_t prefix_len = (uint32_t)strlen(prefix);
    for (uint32_t i = 0; i < table_sort_cap; i++) {
        uint32_t value = table_sort_cap - 1 - i;
        memcpy(prefixed_rows[i], prefix, prefix_len);
        prefixed_rows[i][prefix_len] = (uint8_t)('0' + value / hundred);
        prefixed_rows[i][prefix_len + 1] = (uint8_t)('0' + (value / decimal_base) % decimal_base);
        prefixed_rows[i][prefix_len + 2] = (uint8_t)('0' + value % decimal_base);
        prefixed_texts[i].bytes = prefixed_rows[i];
        prefixed_texts[i].length = prefix_len + 3;
    }
}

static void text_sort_orders_256_prefixed_rows(ctest_t *test) {
    fill_prefixed_rows();
    sort_text_array(prefixed_texts, table_sort_cap, false);
    for (uint32_t i = 0; i < table_sort_cap; i++) {
        CHECK_EQ_U64(test, text_order[i], table_sort_cap - 1 - i);
    }
    sort_text_array(prefixed_texts, table_sort_cap, true);
    for (uint32_t i = 0; i < table_sort_cap; i++) {
        CHECK_EQ_U64(test, text_order[i], i);
    }
}

static void text_compare_folds_latin_one_and_greek(ctest_t *test) {
    CHECK(test, table_text_compare(bytes_of("Éclair"), bytes_of("éclair")) == 0);
    CHECK(test, table_text_compare(bytes_of("Øresund"), bytes_of("øresund")) == 0);
    CHECK(test, table_text_compare(bytes_of("Άλφα"), bytes_of("άλφα")) == 0);
    CHECK(test, table_text_compare(bytes_of("Σοφός"), bytes_of("σοφός")) == 0);
    CHECK(test, table_text_compare(bytes_of("ς"), bytes_of("Σ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Όνομα"), bytes_of("όνομα")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ώρα"), bytes_of("ώρα")) == 0);
    CHECK(test, table_text_compare(bytes_of("×"), bytes_of("÷")) != 0);
}

static void text_compare_handles_code_point_256_and_cyrillic_pairs(ctest_t *test) {
    CHECK(test, table_text_compare(bytes_of("Invoice Ābc 2"), bytes_of("Invoice Ābc 1")) > 0);
    CHECK(test, table_text_compare(bytes_of("Invoice Ā"), bytes_of("Invoice a")) > 0);
    CHECK(test, table_text_compare(bytes_of("Ґанок"), bytes_of("ґанок")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ғалым"), bytes_of("ғалым")) == 0);
    CHECK(test, table_text_compare(bytes_of("Әдеп"), bytes_of("әдеп")) == 0);
    CHECK(test, table_text_compare(bytes_of("Өзен"), bytes_of("өзен")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ӂ"), bytes_of("ӂ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ӏ"), bytes_of("ӏ")) == 0);
}

static void text_compare_folds_extended_greek_pairs(ctest_t *test) {
    CHECK(test, table_text_compare(bytes_of("Ͱ"), bytes_of("ͱ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ͳ"), bytes_of("ͳ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ͷ"), bytes_of("ͷ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ϳ"), bytes_of("ϳ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ϗ"), bytes_of("ϗ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ϙ"), bytes_of("ϙ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ϸ"), bytes_of("ϸ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ϻ"), bytes_of("ϻ")) == 0);
}

static void text_compare_folds_greek_symbol_pairs(ctest_t *test) {
    CHECK(test, table_text_compare(bytes_of("ϴ"), bytes_of("θ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ϲ"), bytes_of("ϲ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ͻ"), bytes_of("ͻ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ͼ"), bytes_of("ͼ")) == 0);
    CHECK(test, table_text_compare(bytes_of("Ͽ"), bytes_of("ͽ")) == 0);
}


CTEST_SUITE("table",
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_table_to_its_catalog", the_core_binds_table_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "fixed_point_figures_need_no_floats", fixed_point_figures_need_no_floats },
            { "elapsed_times_read_as_hours_minutes_seconds", elapsed_times_read_as_hours_minutes_seconds },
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
            { "sort_keys_order_text_and_dates", sort_keys_order_text_and_dates },
            { "text_sort_breaks_ties_past_key_bytes", text_sort_breaks_ties_past_key_bytes },
            { "text_keys_and_compare_agree_on_overlong_utf8", text_keys_and_compare_agree_on_overlong_utf8 },
            { "text_sort_folds_cyrillic_and_keeps_order", text_sort_folds_cyrillic_and_keeps_order },
            { "text_sort_orders_256_prefixed_rows", text_sort_orders_256_prefixed_rows },
            { "text_compare_folds_latin_one_and_greek", text_compare_folds_latin_one_and_greek },
            { "text_compare_handles_code_point_256_and_cyrillic_pairs", text_compare_handles_code_point_256_and_cyrillic_pairs },
            { "text_compare_folds_extended_greek_pairs", text_compare_folds_extended_greek_pairs },
            { "text_compare_folds_greek_symbol_pairs", text_compare_folds_greek_symbol_pairs })
