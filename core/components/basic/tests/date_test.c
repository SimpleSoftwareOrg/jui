#include <string.h>

#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "records/records.h"

enum {
    buffer_bytes = 512,
    node_root = 0,
    node_date = 1,
    viewport_width = 400,
    viewport_height = 200
};

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static RecordsWriter writer;
static uint32_t sequence;

static uint32_t text_length(const char *text) {
    return (uint32_t)strlen(text);
}

static RecordsSpan tail_text(const char *text) {
    return records_writer_tail(&writer, text, text_length(text));
}

static void *open_record(uint32_t kind) {
    sequence++;
    records_writer_open(&writer, buffer, buffer_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static void finish_record(ctest_t *test) {
    JuiBytes bytes = {buffer, records_writer_finish(&writer)};
    CHECK_EQ_U64(test, jui_engine_apply(&engine, bytes), jui_apply_ok);
}

static void add_component(ctest_t *test, uint32_t component, const char *name, const char *type) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = component;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = tail_text(name);
    record->type_name = tail_text(type);
    finish_record(test);
}

static void set_text(ctest_t *test, uint32_t component, const char *key, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = tail_text(key);
    record->text = tail_text(text);
    finish_record(test);
}

static void set_flag(ctest_t *test, uint32_t component, const char *key, bool value) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = component;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->key_name = tail_text(key);
    record->number = value ? 1 : 0;
    finish_record(test);
}

static void setup_tree(ctest_t *test) {
    uint32_t children[] = {node_date};
    add_component(test, node_root, "root", "Column");
    add_component(test, node_date, "day", "DateTimeInput");
    RecordsChildren *list = open_record(records_kind_children);
    list->component = node_root;
    list->key = RECORDS_NONE;
    list->template = RECORDS_NONE;
    list->count = 1;
    list->key_name = tail_text("children");
    list->list = records_writer_tail(&writer, children, sizeof children);
    finish_record(test);
}

static void setup_surface(ctest_t *test) {
    jui_engine_init(&engine);
    sequence = 0;
    RecordsCatalog *catalog = open_record(records_kind_catalog);
    catalog->catalog = 0;
    catalog->catalog_id = tail_text(basic_id);
    finish_record(test);
    RecordsSurfaceCreate *surface = open_record(records_kind_surface_create);
    surface->catalog = 0;
    surface->surface_id = tail_text("main");
    finish_record(test);
    RecordsViewport *viewport = open_record(records_kind_viewport);
    viewport->width = viewport_width;
    viewport->height = viewport_height;
    viewport->scale = jui_scale_unit;
    finish_record(test);
    setup_tree(test);
}

static void setup_date(ctest_t *test, bool want_day, bool want_time, const char *value) {
    setup_surface(test);
    set_flag(test, node_date, "enableDate", want_day);
    set_flag(test, node_date, "enableTime", want_time);
    set_text(test, node_date, "value", value);
}

static uint32_t date_node(ctest_t *test, bool invalid) {
    uint32_t row = jui_component_row(&engine.tables, node_date);
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.row[engine.frame.a11y[i].node] == row) {
            found = engine.frame.a11y[i].node;
            CHECK(test, ((engine.frame.a11y[i].flags & sdk_a11y_invalid) != 0) == invalid);
        }
    }
    CHECK(test, found != 0);
    return found;
}

static void check_description(ctest_t *test, const char *expected, bool invalid) {
    jui_engine_frame(&engine);
    uint32_t found = date_node(test, invalid);
    for (uint32_t i = 0; i < engine.frame.description_count; i++) {
        const JuiDescription *entry = &engine.frame.descriptions[i];
        if (entry->node == found) {
            CHECK_EQ_U64(test, entry->length, text_length(expected));
            CHECK(test, memcmp(engine.frame.text + entry->offset, expected, entry->length) == 0);
            return;
        }
    }
    CHECK_EQ_U64(test, text_length(expected), 0);
}

static void leap_centuries_and_moment_faults(ctest_t *test) {
    setup_date(test, true, false, "1900-02-29");
    check_description(test, "No such day", true);
    setup_date(test, true, false, "2000-02-29");
    check_description(test, "YYYY-MM-DD", false);
    setup_date(test, true, true, "2027-02-29 10:00");
    check_description(test, "No such day or time", true);
    setup_date(test, true, true, "2027-02-28 24:00");
    check_description(test, "No such day or time", true);
    setup_date(test, true, true, "bad");
    check_description(test, "Write it as 2026-12-31 14:30", true);
}

static void bounds_and_zone_tails(ctest_t *test) {
    setup_date(test, true, false, "2027-05-01");
    set_text(test, node_date, "min", "2027-06-01");
    check_description(test, "From 2027-06-01", true);
    setup_date(test, true, false, "2027-07-01");
    set_text(test, node_date, "max", "2027-06-30");
    check_description(test, "Up to 2027-06-30", true);
    setup_date(test, true, true, "2027-06-01 09:00");
    set_text(test, node_date, "min", "2027-06-01T10:00");
    set_text(test, node_date, "max", "2027-06-02 12:00");
    check_description(test, "From 2027-06-01 10:00 to 2027-06-02 12:00", true);
    setup_date(test, false, true, "10:00:05.5+02:00");
    check_description(test, "HH:MM", false);
    setup_date(test, false, true, "10:00Z");
    check_description(test, "HH:MM", false);
    setup_date(test, false, true, "10:00x");
    check_description(test, "Write it as 14:30", true);
}

CTEST_SUITE("basic_date",
            { "leap_centuries_and_moment_faults", leap_centuries_and_moment_faults },
            { "bounds_and_zone_tails", bounds_and_zone_tails })
