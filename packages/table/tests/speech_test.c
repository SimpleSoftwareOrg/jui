#include "ctest/ctest.h"
#include "packages/table/table.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    table_slot = 1,
    statistic_kind = 5,
    statistic_value_slot = 1,
    statistic_precision_slot = 2,
    statistic_prefix_slot = 3,
    statistic_suffix_slot = 4,
    statistic_since_slot = 6,
    buffer_bytes = 512,
    scratch_bytes = 256
};

static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static char prefix_text[scratch_bytes + 4];
static char expected_text[scratch_bytes];

static void apply_record(RecordsWriter *writer, ctest_t *test) {
    uint32_t length = records_writer_finish(writer);
    JuiBytes bytes = {buffer, length > 0 ? length : 0};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, bytes), jui_apply_ok);
}

static void open_statistic(ctest_t *test) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = table_slot;
    catalog->catalog_hash = table_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, table_id, (uint32_t)strlen(table_id));
    apply_record(&writer, test);
    CHECK_EQ_U64(test, jui_engine_register(&engine, table_package()), jui_package_ok);
    records_writer_open(&writer, buffer, buffer_bytes, 2);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = table_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_record(&writer, test);
    records_writer_open(&writer, buffer, buffer_bytes, 3);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = 0;
    component->catalog = table_slot;
    component->type = statistic_kind;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply_record(&writer, test);
}

static void set_text(ctest_t *test, uint32_t slot, const char *text, uint32_t length) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, 4 + slot);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = 0;
    record->component = 0;
    record->key = slot;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, length);
    apply_record(&writer, test);
}

static void set_number(ctest_t *test, uint32_t slot, double value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, 4 + slot);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = 0;
    record->component = 0;
    record->key = slot;
    record->value = records_value_number;
    record->number = value;
    apply_record(&writer, test);
}

static void paint_statistic(ctest_t *test) {
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_count, 1);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void check_spoken(ctest_t *test, const void *expected, uint32_t length) {
    const JuiA11y *entry = &engine.frame.a11y[0];
    CHECK_EQ_MEM(test, engine.frame.text + entry->value_offset, entry->value_length, expected, length);
}

static uint32_t fill_two_byte_prefix(uint32_t lead_ascii, uint32_t pairs) {
    uint32_t used = 0;
    for (uint32_t i = 0; i < lead_ascii; i++) {
        prefix_text[used] = 'a';
        used++;
    }
    for (uint32_t i = 0; i < pairs; i++) {
        prefix_text[used] = (char)0xC3;
        prefix_text[used + 1] = (char)0xA9;
        used += 2;
    }
    return used;
}

static void number_at_buffer_edge_is_dropped_whole_and_stops(ctest_t *test) {
    memset(prefix_text, 'x', 254);
    open_statistic(test);
    set_text(test, statistic_prefix_slot, prefix_text, 254);
    set_number(test, statistic_value_slot, 1234);
    set_text(test, statistic_suffix_slot, "%", 1);
    paint_statistic(test);
    check_spoken(test, prefix_text, 254);
}

static void negative_decimal_at_buffer_edge_is_dropped_whole(ctest_t *test) {
    memset(prefix_text, 'y', 252);
    open_statistic(test);
    set_text(test, statistic_prefix_slot, prefix_text, 252);
    set_number(test, statistic_value_slot, -1234);
    set_number(test, statistic_precision_slot, 2);
    set_text(test, statistic_suffix_slot, "%", 1);
    paint_statistic(test);
    check_spoken(test, prefix_text, 252);
}

static void elapsed_at_buffer_edge_is_dropped_whole_and_stops(ctest_t *test) {
    memset(prefix_text, 'z', 254);
    open_statistic(test);
    set_text(test, statistic_prefix_slot, prefix_text, 254);
    set_text(test, statistic_since_slot, "2026-01-01T00:00:00Z", 20);
    set_text(test, statistic_suffix_slot, "s", 1);
    paint_statistic(test);
    check_spoken(test, prefix_text, 254);
}

static void number_fitting_exactly_drops_overflowing_suffix(ctest_t *test) {
    memset(prefix_text, 'p', 252);
    memcpy(expected_text, prefix_text, 252);
    memcpy(expected_text + 252, "1234", 4);
    open_statistic(test);
    set_text(test, statistic_prefix_slot, prefix_text, 252);
    set_number(test, statistic_value_slot, 1234);
    set_text(test, statistic_suffix_slot, "%", 1);
    paint_statistic(test);
    check_spoken(test, expected_text, scratch_bytes);
}

static void two_byte_prefix_cuts_at_character_boundary_and_stops(ctest_t *test) {
    uint32_t length = fill_two_byte_prefix(1, 128);
    open_statistic(test);
    set_text(test, statistic_prefix_slot, prefix_text, length);
    set_number(test, statistic_value_slot, 42);
    set_text(test, statistic_suffix_slot, "%", 1);
    paint_statistic(test);
    check_spoken(test, prefix_text, 255);
}

static void aligned_two_byte_prefix_keeps_full_256_and_stops(ctest_t *test) {
    uint32_t length = fill_two_byte_prefix(0, 129);
    open_statistic(test);
    set_text(test, statistic_prefix_slot, prefix_text, length);
    set_number(test, statistic_value_slot, 42);
    set_text(test, statistic_suffix_slot, "%", 1);
    paint_statistic(test);
    check_spoken(test, prefix_text, scratch_bytes);
}

static void long_suffix_after_number_is_dropped_whole(ctest_t *test) {
    uint32_t length = fill_two_byte_prefix(1, 127);
    open_statistic(test);
    set_number(test, statistic_value_slot, 42);
    set_text(test, statistic_suffix_slot, prefix_text, length);
    paint_statistic(test);
    check_spoken(test, "42", 2);
}

CTEST_SUITE("table_speech",
            { "number_at_buffer_edge_is_dropped_whole_and_stops", number_at_buffer_edge_is_dropped_whole_and_stops },
            { "negative_decimal_at_buffer_edge_is_dropped_whole", negative_decimal_at_buffer_edge_is_dropped_whole },
            { "elapsed_at_buffer_edge_is_dropped_whole_and_stops", elapsed_at_buffer_edge_is_dropped_whole_and_stops },
            { "number_fitting_exactly_drops_overflowing_suffix", number_fitting_exactly_drops_overflowing_suffix },
            { "two_byte_prefix_cuts_at_character_boundary_and_stops", two_byte_prefix_cuts_at_character_boundary_and_stops },
            { "aligned_two_byte_prefix_keeps_full_256_and_stops", aligned_two_byte_prefix_keeps_full_256_and_stops },
            { "long_suffix_after_number_is_dropped_whole", long_suffix_after_number_is_dropped_whole })
