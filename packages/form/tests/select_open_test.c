#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1,
    buffer_bytes = 512,
    program_bytes = 128,
    slot_root = 0,
    slot_drink = 1,
    slot_tea = 2,
    slot_button = 3,
    slot_button_text = 4,
    slot_empty = 5,
    mode_fixed = 0,
    mode_bound = 1,
    mode_unbound = 2
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static _Alignas(8) uint8_t buffer[buffer_bytes];
static RecordsProgramWriter program_writer;
static uint32_t sequence;

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void start_page(void) {
    RecordsWriter writer;
    sequence = 0;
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
    viewport->height = 320;
    apply(&writer);
}

static void add_basic(uint32_t slot, const char *name, const char *type) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = slot;
    component->catalog = 0;
    component->type_name = records_writer_tail(&writer, type, (uint32_t)strlen(type));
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

static void set_flag(uint32_t slot, uint32_t key, const char *key_name, uint32_t value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsProperty *property = records_writer_start(&writer, records_kind_property, 0);
    property->surface = 0;
    property->component = slot;
    property->key = key;
    property->value = records_value_boolean;
    property->number = value;
    property->key_name = records_writer_tail(&writer, key_name, (uint32_t)strlen(key_name));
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

static void set_empty_list(uint32_t slot, uint32_t key, const char *key_name) {
    uint8_t program[program_bytes];
    RecordsWriter writer;
    records_program_reset(&program_writer);
    records_program_emit(&program_writer, records_op_list, 0, 0);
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

static void write_bool(const char *path, bool value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_boolean;
    write->number = value ? 1 : 0;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply(&writer);
}

static void write_empty_array(const char *path) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsDataWrite *write = records_writer_start(&writer, records_kind_data_write, 0);
    write->surface = 0;
    write->value = records_value_array;
    write->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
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

static void send_text(const char *value) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsText *text = records_writer_start(&writer, records_kind_text, 0);
    text->phase = records_text_commit;
    text->text = records_writer_tail(&writer, value, (uint32_t)strlen(value));
    apply(&writer);
    jui_engine_frame(&engine);
}

static void send_key(uint32_t named) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsKey *key = records_writer_start(&writer, records_kind_key, 0);
    key->phase = records_key_down;
    key->code = records_key_named_base + named;
    apply(&writer);
    jui_engine_frame(&engine);
}

static uint32_t node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return jui_row_none;
}

static bool select_expanded(void) {
    uint32_t node = node_of(slot_drink);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return (engine.frame.a11y[i].flags & sdk_a11y_expanded) != 0;
        }
    }
    return false;
}

static bool draws_text(const char *wanted) {
    uint32_t length = (uint32_t)strlen(wanted);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        JuiBytes text = jui_engine_draw_text(&engine, draw);
        if (draw->kind == jui_draw_text && text.length == length && memcmp(text.bytes, wanted, length) == 0) {
            return true;
        }
    }
    return false;
}

static void check_data_bool(ctest_t *test, const char *path, bool expected) {
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, 0), (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)});
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, found), jui_kind_bool);
    CHECK_EQ_U64(test, jui_data_flag(&engine.data, found) ? 1 : 0, expected ? 1 : 0);
}

static void configure_select(uint32_t mode) {
    set_text(slot_drink, 0, "label", "Drink");
    set_text(slot_drink, 3, "placeholder", "Choose a drink");
    if (mode == mode_fixed) {
        set_empty_list(slot_drink, 1, "value");
        set_flag(slot_drink, 4, "open", 1);
    } else {
        set_bound(slot_drink, 1, "value", "/drink");
        write_empty_array("/drink");
    }
    if (mode == mode_bound) {
        set_bound(slot_drink, 4, "open", "/open");
        write_bool("/open", true);
    }
}

static void build_select_page(uint32_t mode) {
    uint32_t root_kids[] = {slot_drink, slot_button};
    uint32_t drink_kids[] = {slot_tea};
    uint32_t button_kids[] = {slot_button_text};
    start_page();
    add_basic(slot_root, "root", "Column");
    add_form(slot_drink, "drink", 0);
    configure_select(mode);
    add_form(slot_tea, "tea", 1);
    set_text(slot_tea, 0, "label", "Tea");
    set_text(slot_tea, 1, "value", "tea");
    add_basic(slot_button, "button", "Button");
    add_basic(slot_button_text, "button_text", "Text");
    set_text(slot_button_text, 0, "text", "Next");
    set_children(slot_root, root_kids, 2);
    set_children(slot_drink, drink_kids, 1);
    set_children(slot_button, button_kids, 1);
    jui_engine_frame(&engine);
}

static uint32_t row_of(uint32_t slot) {
    return jui_component_row(&engine.tables, slot);
}

static void tab_past_select(ctest_t *test) {
    send_key(records_named_tab);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_drink));
    send_key(records_named_tab);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_button));
}

static void check_list_shown(ctest_t *test, bool shown) {
    CHECK_EQ_U64(test, select_expanded() ? 1 : 0, shown ? 1 : 0);
    CHECK_EQ_U64(test, draws_text("Tea") ? 1 : 0, shown ? 1 : 0);
}

static void fixed_open_stays_open_when_focus_leaves(ctest_t *test) {
    build_select_page(mode_fixed);
    check_list_shown(test, true);
    tab_past_select(test);
    check_list_shown(test, true);
    jui_engine_frame(&engine);
    check_list_shown(test, true);
}

static void bound_open_closes_when_focus_leaves(ctest_t *test) {
    build_select_page(mode_bound);
    check_list_shown(test, true);
    tab_past_select(test);
    check_data_bool(test, "/open", false);
    check_list_shown(test, false);
    jui_engine_frame(&engine);
    check_data_bool(test, "/open", false);
    check_list_shown(test, false);
}

static void unbound_open_closes_when_focus_leaves(ctest_t *test) {
    build_select_page(mode_unbound);
    check_list_shown(test, false);
    send_key(records_named_tab);
    send_key(records_named_enter);
    check_list_shown(test, true);
    send_key(records_named_tab);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_button));
    check_list_shown(test, false);
    jui_engine_frame(&engine);
    check_list_shown(test, false);
}

static void build_letter_select_page(void) {
    uint32_t root_kids[] = {slot_drink};
    uint32_t drink_kids[] = {slot_empty, slot_button, slot_tea};
    start_page();
    add_basic(slot_root, "root", "Column");
    add_form(slot_drink, "drink", 0);
    configure_select(mode_bound);
    add_form(slot_empty, "empty", 1);
    set_text(slot_empty, 0, "label", "");
    set_text(slot_empty, 1, "value", "empty");
    add_form(slot_button, "short", 1);
    set_text(slot_button, 0, "label", " A");
    set_text(slot_button, 1, "value", "short");
    add_form(slot_tea, "tea", 1);
    set_bound(slot_tea, 0, "label", "/label");
    set_text(slot_tea, 1, "value", "tea");
    write_text("/label", "Tea");
    set_children(slot_root, root_kids, 1);
    set_children(slot_drink, drink_kids, 3);
    jui_engine_frame(&engine);
}

static void letter_skips_empty_and_reads_updated_label(ctest_t *test) {
    build_letter_select_page();
    send_key(records_named_tab);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_drink));
    send_text("\xD0\xBA");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_drink));
    send_text(" ");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_drink));
    write_text("/label", "Mocha");
    jui_engine_frame(&engine);
    send_text("t");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_drink));
    send_text("m");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_tea));
    send_text("\xD0\xBA");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_tea));
    send_text(" ");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_tea));
}

static void set_template(uint32_t slot, uint32_t item, const char *path) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, ++sequence);
    RecordsChildren *children = records_writer_start(&writer, records_kind_children, 0);
    children->surface = 0;
    children->component = slot;
    children->key = RECORDS_NONE;
    children->template = item;
    children->key_name = records_writer_tail(&writer, "children", (uint32_t)strlen("children"));
    children->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply(&writer);
}


static void suggest_without_children_has_no_panel(ctest_t *test) {
    uint32_t root_kids[] = {slot_drink};
    start_page();
    add_basic(slot_root, "root", "Column");
    add_form(slot_drink, "city", 2);
    set_text(slot_drink, 0, "label", "City");
    set_text(slot_drink, 1, "value", "So");
    set_children(slot_root, root_kids, 1);
    jui_engine_frame(&engine);
    send_key(records_named_tab);
    uint32_t node = node_of(slot_drink);
    CHECK(test, node != jui_row_none && engine.frame.count[node] == 0);
}

static void select_of_empty_list_has_no_panel(ctest_t *test) {
    uint32_t root_kids[] = {slot_drink};
    start_page();
    add_basic(slot_root, "root", "Column");
    add_form(slot_drink, "drink", 0);
    configure_select(mode_bound);
    add_form(slot_tea, "tea", 1);
    set_text(slot_tea, 1, "value", "tea");
    write_empty_array("/none");
    set_template(slot_drink, slot_tea, "/none");
    set_children(slot_root, root_kids, 1);
    jui_engine_frame(&engine);
    uint32_t node = node_of(slot_drink);
    CHECK(test, node != jui_row_none && engine.frame.count[node] == 1 && engine.frame.count[engine.frame.first[node]] == 0);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 0);
}

static void build_prefix_page(const char *label) {
    uint32_t root_kids[] = {slot_drink};
    uint32_t drink_kids[] = {slot_empty, slot_button, slot_tea};
    start_page();
    add_basic(slot_root, "root", "Column");
    add_form(slot_drink, "drink", 0);
    configure_select(mode_bound);
    add_form(slot_empty, "first", 1);
    set_bound(slot_empty, 0, "label", "/label");
    set_text(slot_empty, 1, "value", "first");
    add_form(slot_button, "num", 1);
    set_text(slot_button, 0, "label", "1234");
    set_text(slot_button, 1, "value", "num");
    add_form(slot_tea, "sofia", 1);
    set_text(slot_tea, 0, "label", "Sofia");
    set_text(slot_tea, 1, "value", "sofia");
    write_text("/label", label);
    set_children(slot_root, root_kids, 1);
    set_children(slot_drink, drink_kids, 3);
    jui_engine_frame(&engine);
}

static void check_prefix_letters(ctest_t *test, const char *letters) {
    for (uint32_t i = 0; letters[i] != 0; i++) {
        char one[2] = {letters[i], 0};
        send_text(one);
    }
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_empty));
}

static void prefix_cap_shrink_and_close_reset(ctest_t *test) {
    build_prefix_page("abcdefghijklmnopqrstuvwx1234");
    send_key(records_named_tab);
    check_prefix_letters(test, "abcdefghijklmnopqrstuvwx");
    send_text("1");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_button));
}

static void prefix_shrink_and_close(ctest_t *test) {
    build_prefix_page("Sa");
    send_key(records_named_tab);
    check_prefix_letters(test, "Sa");
    write_text("/label", "S");
    jui_engine_frame(&engine);
    send_text("s");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_tea));
    write_text("/label", "Sandanski");
    jui_engine_frame(&engine);
    send_text("s");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_empty));
    send_key(records_named_escape);
    send_key(records_named_enter);
    send_key(records_named_arrow_down);
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_empty));
    send_text("o");
    CHECK_EQ_U64(test, engine.focus.row, row_of(slot_empty));
}

CTEST_SUITE("select_open",
            {"fixed_open_stays_open_when_focus_leaves", fixed_open_stays_open_when_focus_leaves},
            {"bound_open_closes_when_focus_leaves", bound_open_closes_when_focus_leaves},
            {"unbound_open_closes_when_focus_leaves", unbound_open_closes_when_focus_leaves},
            {"letter_skips_empty_and_reads_updated_label", letter_skips_empty_and_reads_updated_label},
            {"suggest_without_children_has_no_panel", suggest_without_children_has_no_panel},
            {"select_of_empty_list_has_no_panel", select_of_empty_list_has_no_panel},
            {"prefix_cap_shrink_and_close_reset", prefix_cap_shrink_and_close_reset},
            {"prefix_shrink_and_close", prefix_shrink_and_close})
