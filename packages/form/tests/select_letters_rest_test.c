#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <limits.h>
#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "core/host/host.h"
#include "records/records.h"
#include "theme/theme.h"

enum {
    form_slot = 1,
    buffer_bytes = 512,
    program_bytes = 128,
    slot_root = 0,
    slot_select = 1,
    slot_first = 2,
    slot_second = 3,
    slot_third = 4,
    kind_select = 0,
    kind_option = 1,
    prop_label = 0,
    prop_value = 1,
    prop_open = 4,
    prop_searchable = 5,
    us_per_ms = 1000,
    rest_ms = 1000,
    word_ended = 1,
    item_mark_bit = 268435456u
};

static const uint32_t item_anchor_bit = 2147483648u;

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint64_t now_us;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    JuiApplyStatus status = jui_engine_apply(&engine, bytes);
    (void)status;
}

static void frame_at(uint64_t millis) {
    RecordsWriter writer;
    now_us = millis * us_per_ms;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsFrame *frame = records_writer_start(&writer, records_kind_frame, 0);
    frame->time = now_us;
    frame->wall = 1766000000000ull + millis;
    apply(&writer);
    jui_engine_frame(&engine);
}

static void start_page(void) {
    RecordsWriter writer;
    sequence = 0;
    now_us = 0;
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_REDUCED, 100);
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsCatalog *catalog = records_writer_start(&writer, records_kind_catalog, 0);
    catalog->catalog = form_slot;
    catalog->catalog_hash = form_package()->catalog_hash;
    catalog->catalog_id = records_writer_tail(&writer, form_id, (uint32_t)strlen(form_id));
    apply(&writer);
    (void)jui_engine_register(&engine, form_package());
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = 390;
    viewport->height = 400;
    apply(&writer);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->component = slot;
    component->type_name = records_writer_tail(&writer, type, (uint32_t)strlen(type));
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void add_form(uint32_t slot, const char *name, uint32_t type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->component = slot;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void set_children(uint32_t slot, const uint32_t *kids, uint32_t count) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    apply(&writer);
}

static void set_text(uint32_t slot, uint32_t key, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->component = slot;
    property->key = key;
    property->value = records_value_string;
    property->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
}

static void set_flag(uint32_t slot, uint32_t key, uint32_t value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->component = slot;
    property->key = key;
    property->value = records_value_boolean;
    property->number = value;
    apply(&writer);
}

static void set_bound(uint32_t slot, uint32_t key, const char *path) {
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->component = slot;
    property->key = key;
    property->value = records_value_program;
    property->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void write_bool(const char *path, bool value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_boolean;
    write->number = value ? 1 : 0;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply(&writer);
}

static void write_empty_array(const char *path) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->value = records_value_array;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply(&writer);
}

static void send_text(const char *value, uint64_t millis) {
    RecordsWriter writer;
    now_us = millis * us_per_ms;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsText *text = records_writer_start(&writer, records_kind_text, 0);
    text->phase = records_text_commit;
    text->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
    frame_at(millis);
}

static void send_key_code(uint32_t code, uint64_t millis) {
    RecordsWriter writer;
    now_us = millis * us_per_ms;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = code;
    apply(&writer);
    frame_at(millis);
}

static void send_key(uint32_t named, uint64_t millis) {
    send_key_code(records_key_named_base + named, millis);
}

static void send_pointer(uint32_t phase, uint32_t slot, uint64_t millis) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    uint32_t node = 0;
    while (node < engine.frame.nodes && engine.frame.row[node] != row) {
        node++;
    }
    SdkPoint pos = engine.frame.point[node];
    SdkSize size = engine.frame.size[node];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->phase = phase;
    pointer->time = millis * us_per_ms;
    pointer->pos_x = (int32_t)(sdk_left(pos) + sdk_width(size) / 2) * jui_pointer_unit;
    pointer->pos_y = (int32_t)(sdk_top(pos) + sdk_height(size) / 2) * jui_pointer_unit;
    apply(&writer);
    frame_at(millis);
}

static uint32_t row_of(uint32_t slot) {
    return jui_component_row(&engine.tables, slot);
}

static uint32_t kept_value(uint32_t slot, uint32_t bit) {
    uint32_t row = row_of(slot);
    uint32_t want = jui_row_none ^ bit;
    for (uint32_t i = 0; i < engine.item_states.count; i++) {
        if (engine.item_states.items[i].row == row && engine.item_states.items[i].item == want) {
            return engine.item_states.items[i].value;
        }
    }
    return 0;
}

static bool data_first_is(const char *path, const char *want) {
    uint32_t first = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
    JuiBytes text = jui_data_text(&engine.data, first);
    return text.length == strlen(want) && memcmp(text.bytes, want, text.length) == 0;
}

static void add_option(uint32_t slot, const char *name, const char *label) {
    add_form(slot, name, kind_option);
    set_text(slot, prop_label, label);
    set_text(slot, prop_value, label);
}

static void build_page(const char *first, const char *second, const char *third, bool fixed) {
    uint32_t root_kids[] = {slot_select};
    uint32_t options[] = {slot_first, slot_second, slot_third};
    start_page();
    add_basic(slot_root, "root", "Column");
    add_form(slot_select, "city", kind_select);
    set_text(slot_select, prop_label, "City");
    set_bound(slot_select, prop_value, "/city");
    write_empty_array("/city");
    if (fixed) {
        set_flag(slot_select, prop_open, 1);
    } else {
        set_bound(slot_select, prop_open, "/open");
        write_bool("/open", true);
    }
    add_option(slot_first, "a", first);
    add_option(slot_second, "b", second);
    add_option(slot_third, "c", third);
    set_children(slot_root, root_kids, 1);
    set_children(slot_select, options, 3);
    frame_at(0);
    send_key(records_named_tab, 0);
    send_key(records_named_arrow_down, 0);
}

static void letters_within_second_stay_one_word(ctest_t *test) {
    build_page("Sofia", "Sol", "Sozopol", false);
    send_text("s", 100);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_second));
    send_text("o", 400);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_second));
    send_text("z", 700);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_third));
    build_page("Sofia", "Sol", "Sozopol", false);
    send_text("s", 100);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_second));
    send_text("o", 1000);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_second));
    send_text("z", 1900);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_third));
}

static void same_letter_after_pause_advances(ctest_t *test) {
    build_page("Sofia", "Oslo", "Sozopol", false);
    send_text("s", 100);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_third));
    frame_at(1100);
    CHECK_EQ_U64(test, kept_value(slot_select, item_anchor_bit), word_ended);
    send_text("s", 1110);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_first));
    send_text("o", 1600);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_first));
}

static void space_in_word_and_space_key_after_pause(ctest_t *test) {
    build_page("New Haven", "New Town", "New York", false);
    send_text("n", 100);
    send_text("e", 500);
    send_text("w", 900);
    send_text(" ", 1300);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_second));
    frame_at(2400);
    CHECK_EQ_U64(test, kept_value(slot_select, item_anchor_bit), word_ended);
    send_key_code(' ', 2410);
    CHECK(test, data_first_is("/city/0", "New Town"));
}

static void press_held_across_word_end_still_chooses(ctest_t *test) {
    build_page("Sofia", "Oslo", "Sozopol", false);
    send_text("s", 100);
    uint32_t before = kept_value(slot_select, item_mark_bit);
    CHECK(test, before != 0);
    send_pointer(records_pointer_down, slot_second, 500);
    frame_at(1200);
    CHECK_EQ_U64(test, kept_value(slot_select, item_anchor_bit), word_ended);
    CHECK_EQ_U64(test, kept_value(slot_select, item_mark_bit), before);
    send_pointer(records_pointer_up, slot_second, 1210);
    CHECK(test, data_first_is("/city/0", "Oslo"));
}

static void fixed_open_ends_word_and_rests(ctest_t *test) {
    build_page("Sofia", "Oslo", "Sozopol", true);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    send_text("s", 0);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_third));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), (uint64_t)rest_ms * us_per_ms);
    frame_at(999);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), (uint64_t)rest_ms * us_per_ms);
    frame_at(1000);
    CHECK_EQ_U64(test, kept_value(slot_select, item_anchor_bit), word_ended);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    frame_at(2000);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    send_text("s", 2010);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_first));
    frame_at(3020);
    send_text("o", 3030);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_second));
    frame_at(4030);
    CHECK_EQ_U64(test, kept_value(slot_select, item_anchor_bit), word_ended);
    frame_at(4294967296ull);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

static void close_clears_mark_and_anchor(ctest_t *test) {
    build_page("Sofia", "Oslo", "Sozopol", false);
    send_text("s", 100);
    CHECK(test, kept_value(slot_select, item_mark_bit) != 0);
    CHECK(test, kept_value(slot_select, item_anchor_bit) != 0);
    send_key(records_named_escape, 200);
    CHECK_EQ_U64(test, kept_value(slot_select, item_mark_bit), 0);
    CHECK_EQ_U64(test, kept_value(slot_select, item_anchor_bit), 0);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

static void searchable_select_currently_uses_type_ahead(ctest_t *test) {
    build_page("Sofia", "Oslo", "Sozopol", false);
    set_flag(slot_select, prop_searchable, 1);
    frame_at(100);
    send_text("s", 110);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_third));
    frame_at(1120);
    send_text("o", 1130);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_second));
}

CTEST_SUITE("select_letters_rest",
            {"letters_within_second_stay_one_word", letters_within_second_stay_one_word},
            {"same_letter_after_pause_advances", same_letter_after_pause_advances},
            {"space_in_word_and_space_key_after_pause", space_in_word_and_space_key_after_pause},
            {"press_held_across_word_end_still_chooses", press_held_across_word_end_still_chooses},
            {"fixed_open_ends_word_and_rests", fixed_open_ends_word_and_rests},
            {"close_clears_mark_and_anchor", close_clears_mark_and_anchor},
            {"searchable_select_currently_uses_type_ahead", searchable_select_currently_uses_type_ahead})
