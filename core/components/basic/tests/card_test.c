#include <string.h>

#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "records/records.h"

enum {
    buffer_bytes = 512,
    program_bytes = 128,
    view_width = 300,
    view_height = 200,
    slot_root = 0,
    slot_card = 1,
    slot_text = 2
};

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint8_t program[program_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint32_t sequence;

static RecordsSpan tail_text(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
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

static void add_part(ctest_t *test, uint32_t slot, const char *name, const char *type) {
    RecordsComponent *record = open_record(records_kind_component);
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = tail_text(name);
    record->type_name = tail_text(type);
    finish_record(test);
}

static void set_text(ctest_t *test, uint32_t slot, const char *key, const char *text) {
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_string;
    record->key_name = tail_text(key);
    record->text = tail_text(text);
    finish_record(test);
}

static void bind_path(ctest_t *test, uint32_t slot, const char *key, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, program_bytes);
    RecordsProperty *record = open_record(records_kind_property);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_program;
    record->key_name = tail_text(key);
    record->text = records_writer_tail(&writer, program, length);
    finish_record(test);
}

static void set_data(ctest_t *test, const char *path, const char *text) {
    RecordsDataWrite *record = open_record(records_kind_data_write);
    record->value = records_value_string;
    record->path = tail_text(path);
    record->text = tail_text(text);
    finish_record(test);
}

static void set_children(ctest_t *test, uint32_t slot, uint32_t child) {
    RecordsChildren *record = open_record(records_kind_children);
    record->component = slot;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = 1;
    record->key_name = tail_text("child");
    record->list = records_writer_tail(&writer, &child, sizeof child);
    finish_record(test);
}

static void start_card(ctest_t *test) {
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
    viewport->width = view_width;
    viewport->height = view_height;
    viewport->scale = jui_scale_unit;
    finish_record(test);
    add_part(test, slot_root, "root", "Column");
    add_part(test, slot_card, "card", "Card");
    add_part(test, slot_text, "words", "Text");
    set_text(test, slot_text, "text", "Door closes at midnight");
    set_children(test, slot_card, slot_text);
    set_children(test, slot_root, slot_card);
}

static uint32_t card_box(void) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && (draw->style & 0xFF) != sdk_box_surface) {
            return draw->style & 0xFF;
        }
    }
    return sdk_box_count;
}

static void check_box(ctest_t *test, uint32_t wanted) {
    CHECK_EQ_U64(test, card_box(), wanted);
    uint32_t row = jui_component_row(&engine.tables, slot_card);
    const JuiA11y *entry = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.row[engine.frame.a11y[i].node] == row) {
            entry = &engine.frame.a11y[i];
        }
    }
    CHECK(test, entry != 0);
    if (entry != 0) {
        CHECK_EQ_U64(test, entry->role, sdk_role_group);
        CHECK_EQ_U64(test, entry->flags, 0);
        CHECK_EQ_U64(test, entry->text_length, 0);
    }
}

static void plain_warning_unknown_and_bound_cards(ctest_t *test) {
    start_card(test);
    jui_engine_frame(&engine);
    check_box(test, sdk_box_card);

    start_card(test);
    set_text(test, slot_card, "juiTone", "warning");
    jui_engine_frame(&engine);
    check_box(test, sdk_box_card_warning);

    start_card(test);
    set_text(test, slot_card, "juiTone", "loud");
    jui_engine_frame(&engine);
    check_box(test, sdk_box_card);

    start_card(test);
    bind_path(test, slot_card, "juiTone", "/tone");
    set_data(test, "/tone", "warning");
    jui_engine_frame(&engine);
    check_box(test, sdk_box_card_warning);

    set_data(test, "/tone", "error");
    jui_engine_frame(&engine);
    check_box(test, sdk_box_card);
}

CTEST_SUITE("card", { "plain_warning_unknown_and_bound_cards", plain_warning_unknown_and_bound_cards })
