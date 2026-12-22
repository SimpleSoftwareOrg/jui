#include <string.h>

#include "ctest/ctest.h"
#include "records/refusal.h"

enum { surface_index = 3, component_index = 41, refused_sequence = 9, small_bytes = 48 };

static _Alignas(8) uint8_t refused_bytes[128];
static _Alignas(8) uint8_t error_bytes[256];
static const char children_text[] = "The renderer refused a children record";
static const char log_text[] = "The renderer refused a log_append record";

static uint32_t write_one(uint32_t kind) {
    RecordsWriter writer;
    records_writer_open(&writer, refused_bytes, sizeof refused_bytes, refused_sequence);
    RecordsChildren *children = records_writer_start(&writer, kind, RECORDS_NONE);
    children->surface = surface_index;
    children->component = component_index;
    return records_writer_finish(&writer);
}

static RecordsError refusal_of(uint32_t kind, uint32_t *written) {
    RecordsWriter writer;
    records_writer_open(&writer, error_bytes, sizeof error_bytes, 0);
    *written = records_refusal(&writer, refused_bytes, write_one(kind), records_code_validation_failed);
    RecordsError error;
    memcpy(&error, error_bytes, sizeof error);
    return error;
}

static void children_refusal_names_surface_component_and_kind(ctest_t *test) {
    uint32_t written = 0;
    RecordsError error = refusal_of(records_kind_children, &written);
    CHECK(test, written > 0 && records_check(error_bytes, written) == written);
    CHECK_EQ_U64(test, error.header.kind, records_kind_error);
    CHECK_EQ_U64(test, error.header.cause, refused_sequence);
    CHECK_EQ_U64(test, error.code, records_code_validation_failed);
    CHECK_EQ_U64(test, error.surface, surface_index);
    CHECK_EQ_U64(test, error.component, component_index);
    CHECK_EQ_U64(test, error.message.length, sizeof children_text - 1u);
    CHECK(test, memcmp(error_bytes + error.message.offset, children_text, sizeof children_text - 1u) == 0);
}

static void data_refusal_has_a_surface_and_no_component(ctest_t *test) {
    uint32_t written = 0;
    RecordsError error = refusal_of(records_kind_data_write, &written);
    CHECK(test, written > 0);
    CHECK_EQ_U64(test, error.surface, surface_index);
    CHECK_EQ_U64(test, error.component, RECORDS_NONE);
}

static void log_refusal_names_surface_and_component(ctest_t *test) {
    uint32_t written = 0;
    RecordsError error = refusal_of(records_kind_log_append, &written);
    CHECK(test, written > 0 && records_check(error_bytes, written) == written);
    CHECK_EQ_U64(test, error.surface, surface_index);
    CHECK_EQ_U64(test, error.component, component_index);
    CHECK_EQ_U64(test, error.message.length, sizeof log_text - 1u);
    CHECK(test, memcmp(error_bytes + error.message.offset, log_text, sizeof log_text - 1u) == 0);
}

static void platform_records_get_no_refusal(ctest_t *test) {
    uint32_t written = 0;
    (void)refusal_of(records_kind_pointer, &written);
    CHECK_EQ_U64(test, written, 0);
    RecordsWriter writer;
    records_writer_open(&writer, error_bytes, sizeof error_bytes, 0);
    CHECK_EQ_U64(test, records_refusal(&writer, refused_bytes, 4, records_code_validation_failed), 0);
}

static void full_writer_writes_nothing(ctest_t *test) {
    RecordsWriter writer;
    records_writer_open(&writer, error_bytes, small_bytes, 0);
    CHECK_EQ_U64(test, records_refusal(&writer, refused_bytes, write_one(records_kind_children), records_code_validation_failed), 0);
    CHECK_EQ_U64(test, writer.used, 0);
}

CTEST_SUITE("refusal", {"children_refusal_names_surface_component_and_kind", children_refusal_names_surface_component_and_kind},
            {"data_refusal_has_a_surface_and_no_component", data_refusal_has_a_surface_and_no_component},
            {"log_refusal_names_surface_and_component", log_refusal_names_surface_and_component},
            {"platform_records_get_no_refusal", platform_records_get_no_refusal}, {"full_writer_writes_nothing", full_writer_writes_nothing})
