#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1,
    buffer_bytes = 512,
    program_bytes = 256,
    slot_root = 0,
    slot_field = 1,
    slot_option = 2,
    slot_other = 3,
    key_flag_repeated = 1,
    hash_flag_bit = 0x40000000
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;
static uint32_t action_count;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void drain_actions(void) {
    action_count += engine.action_count;
    engine.action_count = 0;
}

static void start_page(void) {
    RecordsWriter writer;
    sequence = 0;
    action_count = 0;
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
    surface->surface = 0;
    surface->catalog = 0;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = 320;
    viewport->height = 400;
    apply(&writer);
}

static void add_basic(uint32_t slot, const char *name, const char *type_name) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = 0;
    component->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    component->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    apply(&writer);
}

static void add_form(uint32_t slot, const char *name, uint32_t type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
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
    children->surface = 0;
    children->component = slot;
    children->template = RECORDS_NONE;
    children->list = records_writer_tail(&writer, kids, count * (uint32_t)sizeof kids[0]);
    apply(&writer);
}

static void set_text(uint32_t slot, uint32_t key, const char *key_name, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_string;
    property->key_name = records_writer_tail(&writer, key_name, (uint32_t)strlen(key_name));
    property->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
}

static void set_bound(uint32_t slot, uint32_t key, const char *key_name, const char *path) {
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_program;
    property->key_name = records_writer_tail(&writer, key_name, (uint32_t)strlen(key_name));
    property->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void set_action(uint32_t slot, uint32_t key, const char *key_name) {
    static const uint8_t key_label[] = "name";
    static const uint8_t event_name[] = "suggest";
    static const uint8_t context_label[] = "context";
    static const uint8_t value_label[] = "v";
    static const uint8_t path_label[] = "/v";
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_string, key_label, 4);
    records_program_text(&program_writer, records_op_string, event_name, 7);
    records_program_text(&program_writer, records_op_string, context_label, 7);
    records_program_text(&program_writer, records_op_string, value_label, 1);
    records_program_text(&program_writer, records_op_path, path_label, 2);
    records_program_emit(&program_writer, records_op_object, 1, 0);
    records_program_emit(&program_writer, records_op_object, 2, 0);
    uint32_t length = records_program_finish(&program_writer, program, sizeof program);
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_program;
    property->flags = records_property_event;
    property->key_name = records_writer_tail(&writer, key_name, (uint32_t)strlen(key_name));
    property->text = records_writer_tail(&writer, program, length);
    apply(&writer);
}

static void write_text(const char *path, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_string;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    write->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
}

static void push_key_mod(uint32_t code, uint32_t modifiers, uint32_t flags) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = code;
    key->modifiers = modifiers;
    key->flags = flags;
    apply(&writer);
    drain_actions();
}

static void push_key(uint32_t code, uint32_t flags) {
    push_key_mod(code, 0, flags);
}

static void push_text(const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsText *text = records_writer_start(&writer, records_kind_text, 0);
    text->phase = records_text_commit;
    text->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
    drain_actions();
}

static void add_page(const char *suggestion) {
    uint32_t root_kids[] = {slot_field, slot_other};
    uint32_t field_kids[] = {slot_option};
    add_basic(slot_root, "root", "Column");
    add_form(slot_field, "ac", 2);
    add_form(slot_option, "s1", 1);
    add_basic(slot_other, "tf", "TextField");
    set_text(slot_field, 0, "label", "City");
    set_bound(slot_field, 1, "value", "/v");
    set_action(slot_field, 3, "action");
    set_text(slot_option, 0, "label", suggestion);
    set_text(slot_option, 1, "value", suggestion);
    set_text(slot_other, 0, "label", "Other");
    set_bound(slot_other, 1, "value", "/other");
    set_children(slot_field, field_kids, 1);
    set_children(slot_root, root_kids, 2);
    write_text("/v", "");
    write_text("/other", "");
    jui_engine_frame(&engine);
}

static void open_on_option(const char *suggestion) {
    start_page();
    add_page(suggestion);
    push_key(records_key_named_base + records_named_tab, 0);
    jui_engine_frame(&engine);
    push_text("\xD0\xB2");
    jui_engine_frame(&engine);
    push_key(records_key_named_base + records_named_arrow_down, 0);
    jui_engine_frame(&engine);
    action_count = 0;
}

static uint32_t word_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    return length;
}

static void check_value(ctest_t *test, const char *expected) {
    static const uint8_t path[] = "/v";
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){path, 2});
    JuiBytes got = jui_data_text(&engine.data, found);
    uint32_t want = word_length(expected);
    CHECK_EQ_U64(test, got.length, want);
    if (got.length == want) {
        CHECK_EQ_U64(test, memcmp(got.bytes, expected, want), 0);
    }
}

static void space_key_and_text_drops_trailing_space(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    CHECK_EQ_U64(test, engine.focus.caret, 4);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_field));
    CHECK_EQ_U64(test, action_count, 1);
}

static void second_space_after_choice_is_inserted(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_text(" ");
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0 ");
    CHECK_EQ_U64(test, action_count, 2);
}

static void enter_then_space_inserts_space(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(records_key_named_base + records_named_enter, 0);
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0 ");
    CHECK_EQ_U64(test, action_count, 2);
}

static void letter_after_space_key_inserts_it(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_text("x");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0x");
}

static void unfocused_paint_clears_pending_drop_space(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_key(records_key_named_base + records_named_tab, 0);
    jui_engine_frame(&engine);
    push_key_mod(records_key_named_base + records_named_tab, records_modifier_shift, 0);
    jui_engine_frame(&engine);
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, " ");
}

static void key_clears_pending_drop_space(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_key(records_key_named_base + records_named_escape, 0);
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0 ");
}

static void held_space_repeats_in_field(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_text(" ");
    push_key(' ', key_flag_repeated);
    push_text(" ");
    push_key(' ', key_flag_repeated);
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0  ");
}

static void push_ime(uint32_t phase, uint32_t start, uint32_t end, const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsText *text = records_writer_start(&writer, records_kind_text, 0);
    text->phase = phase;
    text->cursor_start = start;
    text->cursor_end = end;
    if (value != 0) {
        text->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    }
    apply(&writer);
    drain_actions();
}

static void push_pointer(uint32_t phase, int32_t pos_x, int32_t pos_y) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsPointer *pointer = records_writer_start(&writer, records_kind_pointer, 0);
    pointer->phase = phase;
    pointer->pos_x = pos_x * jui_pointer_unit;
    pointer->pos_y = pos_y * jui_pointer_unit;
    apply(&writer);
    drain_actions();
}

static void press_clears_pending_drop_space(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_pointer(records_pointer_down, 160, 44);
    push_pointer(records_pointer_up, 160, 44);
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0 ");
}

static void change_clears_pending_drop_space(ctest_t *test) {
    open_on_option("\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0");
    push_key(' ', 0);
    push_ime(records_text_preedit, 0, 1, "a");
    push_ime(records_text_preedit, 0, 0, "");
    CHECK_EQ_U64(test, action_count, 1);
    push_text(" ");
    jui_engine_frame(&engine);
    check_value(test, "\xD0\xB2\xD0\xBE\xD0\xB4\xD0\xB0 ");
}

static uint32_t word_with_flag_bit(char word[2]) {
    static const uint8_t letters[] = "abcdefghijklmnopqrstuvwxyz";
    uint32_t pick = 0;
    while (pick < 26 && (jui_bytes_hash((JuiBytes){&letters[pick], 1}) & hash_flag_bit) == 0) {
        pick++;
    }
    if (pick < 26) {
        memcpy(word, &letters[pick], 1);
    }
    return pick;
}

static void hash_with_flag_bit_stays_masked(ctest_t *test) {
    char word[2] = "a";
    CHECK(test, word_with_flag_bit(word) < 26);
    open_on_option(word);
    push_key(records_key_named_base + records_named_enter, 0);
    push_text(" ");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, action_count, 2);
}

static void changed_hash_with_flag_bit_stays_masked(ctest_t *test) {
    char word[2] = "a";
    CHECK(test, word_with_flag_bit(word) < 26);
    open_on_option(word);
    push_key(records_key_named_base + records_named_enter, 0);
    jui_engine_frame(&engine);
    push_ime(records_text_compose_region, 0, 1, 0);
    push_text(word);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, action_count, 1);
}

CTEST_SUITE("suggest_space",
            {"space_key_and_text_drops_trailing_space", space_key_and_text_drops_trailing_space},
            {"second_space_after_choice_is_inserted", second_space_after_choice_is_inserted},
            {"enter_then_space_inserts_space", enter_then_space_inserts_space},
            {"letter_after_space_key_inserts_it", letter_after_space_key_inserts_it},
            {"unfocused_paint_clears_pending_drop_space", unfocused_paint_clears_pending_drop_space},
            {"key_clears_pending_drop_space", key_clears_pending_drop_space},
            {"press_clears_pending_drop_space", press_clears_pending_drop_space},
            {"change_clears_pending_drop_space", change_clears_pending_drop_space},
            {"held_space_repeats_in_field", held_space_repeats_in_field},
            {"hash_with_flag_bit_stays_masked", hash_with_flag_bit_stays_masked},
            {"changed_hash_with_flag_bit_stays_masked", changed_hash_with_flag_bit_stays_masked})
