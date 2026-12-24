#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    surface_first = 0,
    surface_second = 1,
    slot_first = 1,
    slot_second = 2
};

static JuiEngine engine;
static _Alignas(8) uint8_t record_buffer[1024];
static RecordsWriter record_writer;
static uint32_t record_sequence = 1;

static JuiApplyStatus apply_written(void) {
    uint32_t length = records_writer_finish(&record_writer);
    JuiBytes bytes = {record_buffer, length};
    return jui_engine_apply(&engine, bytes);
}

static JuiApplyStatus send_catalog(void) {
    const char *identifier = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
    records_writer_open(&record_writer, record_buffer, sizeof record_buffer, record_sequence++);
    RecordsCatalog *record = records_writer_start(&record_writer, records_kind_catalog, 0);
    record->catalog = 0;
    record->catalog_id = records_writer_tail(&record_writer, identifier, (uint32_t)strlen(identifier));
    return apply_written();
}

static JuiApplyStatus create_surface(uint32_t surface, const char *name) {
    records_writer_open(&record_writer, record_buffer, sizeof record_buffer, record_sequence++);
    RecordsSurfaceCreate *record = records_writer_start(&record_writer, records_kind_surface_create, 0);
    record->surface = surface;
    record->catalog = 0;
    record->surface_id = records_writer_tail(&record_writer, name, (uint32_t)strlen(name));
    return apply_written();
}

static JuiApplyStatus delete_surface(uint32_t surface) {
    records_writer_open(&record_writer, record_buffer, sizeof record_buffer, record_sequence++);
    RecordsSurfaceDelete *record = records_writer_start(&record_writer, records_kind_surface_delete, 0);
    record->surface = surface;
    return apply_written();
}

static JuiApplyStatus add_root(uint32_t surface, uint32_t slot) {
    const char *root = "root";
    const char *type = "Column";
    records_writer_open(&record_writer, record_buffer, sizeof record_buffer, record_sequence++);
    RecordsComponent *record = records_writer_start(&record_writer, records_kind_component, 0);
    record->surface = surface;
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = records_writer_tail(&record_writer, root, (uint32_t)strlen(root));
    record->type_name = records_writer_tail(&record_writer, type, (uint32_t)strlen(type));
    return apply_written();
}

static void put_item_state(uint32_t row, uint32_t item, uint32_t value) {
    JuiItemState state = {row, item, value};
    engine.item_states.items[engine.item_states.count] = state;
    engine.item_states.count++;
}

static void put_local_text(uint32_t row, uint32_t item, const char *bytes) {
    uint32_t length = (uint32_t)strlen(bytes);
    JuiLocalText *text = &engine.local_texts.texts[engine.local_texts.count];
    text->row = row;
    text->item = item;
    text->length = length;
    memcpy(text->bytes, bytes, length);
    engine.local_texts.count++;
}

static void put_kept(uint32_t place, uint32_t row, uint32_t word) {
    engine.tables.kept[place].owner = row;
    engine.tables.kept[place].words[2] = word;
}

static void open_two_surfaces(ctest_t *test) {
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, send_catalog(), jui_apply_ok);
    CHECK_EQ_U64(test, create_surface(surface_first, "first"), jui_apply_ok);
    CHECK_EQ_U64(test, add_root(surface_first, slot_first), jui_apply_ok);
    CHECK_EQ_U64(test, create_surface(surface_second, "second"), jui_apply_ok);
    CHECK_EQ_U64(test, add_root(surface_second, slot_second), jui_apply_ok);
}

static void deleting_one_surface_keeps_other_entries(ctest_t *test) {
    open_two_surfaces(test);
    uint32_t first_row = jui_component_row(&engine.tables, slot_first);
    uint32_t second_row = jui_component_row(&engine.tables, slot_second);
    put_item_state(first_row, 1, 11);
    put_item_state(second_row, 2, 22);
    put_local_text(first_row, 1, "first");
    put_local_text(second_row, 2, "second");
    CHECK_EQ_U64(test, delete_surface(surface_first), jui_apply_ok);
    CHECK_EQ_U64(test, engine.item_states.count, 1);
    CHECK_EQ_U64(test, engine.item_states.items[0].row, second_row);
    CHECK_EQ_U64(test, engine.item_states.items[0].item, 2);
    CHECK_EQ_U64(test, engine.item_states.items[0].value, 22);
    CHECK_EQ_U64(test, engine.local_texts.count, 1);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].row, second_row);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].item, 2);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].length, 6);
    CHECK(test, memcmp(engine.local_texts.texts[0].bytes, "second", 6) == 0);
    CHECK_EQ_U64(test, delete_surface(surface_second), jui_apply_ok);
    CHECK_EQ_U64(test, engine.item_states.count, 0);
    CHECK_EQ_U64(test, engine.local_texts.count, 0);
}

static void deleting_surface_drops_all_interleaved_states(ctest_t *test) {
    open_two_surfaces(test);
    uint32_t first_row = jui_component_row(&engine.tables, slot_first);
    uint32_t second_row = jui_component_row(&engine.tables, slot_second);
    put_item_state(first_row, 1, 11);
    put_item_state(second_row, 2, 22);
    put_item_state(first_row, 3, 33);
    put_local_text(second_row, 2, "keep");
    put_local_text(first_row, 1, "drop");
    CHECK_EQ_U64(test, delete_surface(surface_first), jui_apply_ok);
    CHECK_EQ_U64(test, engine.item_states.count, 1);
    CHECK_EQ_U64(test, engine.item_states.items[0].row, second_row);
    CHECK_EQ_U64(test, engine.item_states.items[0].item, 2);
    CHECK_EQ_U64(test, engine.item_states.items[0].value, 22);
    CHECK_EQ_U64(test, engine.local_texts.count, 1);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].row, second_row);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].length, 4);
    CHECK(test, memcmp(engine.local_texts.texts[0].bytes, "keep", 4) == 0);
}

static void a_component_moved_to_another_surface_starts_afresh(ctest_t *test) {
    open_two_surfaces(test);
    uint32_t row = jui_component_row(&engine.tables, slot_first);
    put_item_state(row, 1, 5);
    put_item_state(jui_component_row(&engine.tables, slot_second), 1, 7);
    CHECK_EQ_U64(test, add_root(surface_first, slot_first), jui_apply_ok);
    CHECK_EQ_U64(test, engine.item_states.count, 2);
    CHECK_EQ_U64(test, add_root(surface_second, slot_first), jui_apply_ok);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_first), row);
    CHECK_EQ_U64(test, engine.item_states.count, 1);
    CHECK_EQ_U64(test, engine.item_states.items[0].value, 7);
}

static void deleting_a_surface_forgets_its_kept_words(ctest_t *test) {
    open_two_surfaces(test);
    put_kept(0, jui_component_row(&engine.tables, slot_first), 11);
    put_kept(1, jui_component_row(&engine.tables, slot_second), 22);
    CHECK_EQ_U64(test, delete_surface(surface_first), jui_apply_ok);
    CHECK_EQ_U64(test, engine.tables.kept[0].owner, jui_row_none);
    CHECK_EQ_U64(test, engine.tables.kept[1].owner, jui_component_row(&engine.tables, slot_second));
}

static void a_component_that_leaves_its_surface_forgets_its_kept_words(ctest_t *test) {
    open_two_surfaces(test);
    put_kept(0, jui_component_row(&engine.tables, slot_first), 11);
    put_kept(1, jui_component_row(&engine.tables, slot_second), 22);
    CHECK_EQ_U64(test, add_root(surface_second, slot_first), jui_apply_ok);
    CHECK_EQ_U64(test, engine.tables.kept[0].owner, jui_row_none);
    CHECK_EQ_U64(test, engine.tables.kept[1].owner, jui_component_row(&engine.tables, slot_second));
}

CTEST_SUITE("surface",
            { "deleting_a_surface_forgets_its_kept_words", deleting_a_surface_forgets_its_kept_words },
            { "a_component_that_leaves_its_surface_forgets_its_kept_words",
              a_component_that_leaves_its_surface_forgets_its_kept_words },
            { "a_component_moved_to_another_surface_starts_afresh", a_component_moved_to_another_surface_starts_afresh },
            { "deleting_one_surface_keeps_other_entries", deleting_one_surface_keeps_other_entries },
            { "deleting_surface_drops_all_interleaved_states", deleting_surface_drops_all_interleaved_states })
