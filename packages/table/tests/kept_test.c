#include "ctest/ctest.h"
#include "packages/table/src/parts.h"
#include "packages/table/table.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/sdk/sdk.h"
#include "records/records.h"

enum {
    scene_bytes = 4096,
    basic_catalog_slot = 0,
    scene_catalog_slot = 1,
    tables_most = 8,
    first_column = 10,
    extra_column = 30,
    press_across = 100,
    press_down = 242,
    press_scale = 64,
    view_width = 900,
    view_height = 2400,
    view_scale = 1024,
    tab_shift = 8,
    tab_settle = 12,
    touch_rounds = 60,
    row_full = 256,
    row_small = 60,
    row_five = 5,
    mode_multiple = 3
};

static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t scene_buffer[scene_bytes];
static uint32_t scene_sequence = 1;
static uint32_t scene_failures;
static RecordsProgramWriter scene_program;

static void scene_apply(RecordsWriter *writer) {
    uint32_t length = records_writer_finish(writer);
    JuiBytes bytes = {scene_buffer, length > 0 ? length : 0};
    scene_failures += jui_engine_apply(&engine, bytes) != jui_apply_ok ? 1 : 0;
}

static void *scene_start(RecordsWriter *writer, uint32_t kind) {
    records_writer_open(writer, scene_buffer, scene_bytes, scene_sequence++);
    return records_writer_start(writer, kind, 0);
}

static void scene_catalog(uint32_t slot, const char *identifier, uint64_t hash) {
    RecordsWriter writer;
    RecordsCatalog *record = scene_start(&writer, records_kind_catalog);
    record->catalog = slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, identifier, (uint32_t)strlen(identifier));
    scene_apply(&writer);
}

static void scene_open(void) {
    RecordsWriter writer;
    scene_failures = 0;
    jui_engine_init(&engine);
    scene_catalog(basic_catalog_slot, basic_id, 0);
    scene_catalog(scene_catalog_slot, table_id, table_package()->catalog_hash);
    scene_failures += jui_engine_register(&engine, table_package()) != jui_package_ok ? 1 : 0;
    RecordsSurfaceCreate *surface = scene_start(&writer, records_kind_surface_create);
    surface->surface = 0;
    surface->catalog = scene_catalog_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    scene_apply(&writer);
}

static void scene_component(uint32_t slot, uint32_t catalog, uint32_t type, const char *name) {
    RecordsWriter writer;
    const char *type_name = catalog == basic_catalog_slot ? "Column" : "";
    RecordsComponent *record = scene_start(&writer, records_kind_component);
    record->surface = 0;
    record->component = slot;
    record->catalog = catalog;
    record->type = type;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    scene_apply(&writer);
}

static void scene_text(uint32_t slot, uint32_t key, const char *text) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    scene_apply(&writer);
}

static void scene_number(uint32_t slot, uint32_t key, double number) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_number;
    record->number = number;
    scene_apply(&writer);
}

static void scene_path(uint32_t slot, uint32_t key, const char *path) {
    static uint8_t program[64];
    RecordsWriter writer;
    records_program_reset(&scene_program);
    records_program_text(&scene_program, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&scene_program, program, sizeof program);
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    scene_apply(&writer);
}

static void scene_children(uint32_t parent, const uint32_t *children, uint32_t count) {
    RecordsWriter writer;
    RecordsChildren *record = scene_start(&writer, records_kind_children);
    record->surface = 0;
    record->component = parent;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->list = records_writer_tail(&writer, children, count * (uint32_t)sizeof children[0]);
    scene_apply(&writer);
}

static void data_number(uint32_t row, uint32_t number) {
    static const uint32_t places[] = {100, 10, 1};
    char path[16] = "/rows/";
    uint32_t length = 6;
    RecordsWriter writer;
    for (uint32_t i = 0; i < 3; i++) {
        if (row >= places[i] || i == 2) {
            path[length++] = (char)('0' + row / places[i] % 10);
        }
    }
    path[length++] = '/';
    path[length++] = 'n';
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_number;
    record->number = number;
    record->path = records_writer_tail(&writer, path, length);
    scene_apply(&writer);
}

static void open_rows(uint32_t rows) {
    RecordsWriter writer;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_array;
    record->path = records_writer_tail(&writer, "/rows", 5);
    scene_apply(&writer);
    for (uint32_t i = 0; i < rows; i++) {
        data_number(i, i);
    }
}

static void open_table(uint32_t place) {
    static const char *const names[] = {"a", "b", "c", "d", "e", "f", "g", "h"};
    static const char *const columns[] = {"i", "j", "k", "l", "m", "n", "o", "p"};
    uint32_t column = first_column + place;
    scene_component(place + 1, scene_catalog_slot, table_data_grid, names[place]);
    scene_path(place + 1, table_data_grid_rows, "/rows");
    scene_component(column, scene_catalog_slot, table_data_column, columns[place]);
    scene_text(column, table_data_column_field, "n");
    scene_number(column, table_data_column_type, table_data_column_type_number);
    scene_children(place + 1, &column, 1);
}

static void open_tables(uint32_t count, uint32_t rows, const char *sort) {
    uint32_t tables[tables_most] = {0};
    scene_open();
    open_rows(rows);
    scene_component(0, basic_catalog_slot, RECORDS_NONE, "root");
    for (uint32_t i = 0; i < count; i++) {
        tables[i] = i + 1;
        open_table(i);
        scene_text(i + 1, table_data_grid_sort, sort);
    }
    scene_children(0, tables, count);
}

static void one_pass(void) {
    for (uint32_t i = 0; i < sdk_child_count(0); i++) {
        (void)table_row_count(sdk_child(0, i));
    }
}

static uint32_t builds_of_three_passes(void) {
    uint32_t before = table_view_builds();
    for (uint32_t i = 0; i < 3; i++) {
        one_pass();
    }
    return table_view_builds() - before;
}

static uint32_t builds_when_still(uint32_t count, uint32_t rows, const char *sort) {
    open_tables(count, rows, sort);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    one_pass();
    return builds_of_three_passes();
}

static void five_tables_are_built_once(ctest_t *test) {
    CHECK_EQ_U64(test, builds_when_still(5, 100, "n:desc"), 0);
    CHECK_EQ_U64(test, builds_when_still(5, 256, ""), 0);
    CHECK_EQ_U64(test, builds_when_still(5, 256, "n:asc"), 0);
    CHECK_EQ_U64(test, builds_when_still(2, 256, "n:desc"), 0);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void a_table_too_many_leaves_the_others_kept(ctest_t *test) {
    CHECK(test, builds_when_still(6, 60, "n:desc") <= 4);
    CHECK(test, builds_when_still(8, 60, "n:desc") <= 14);
    CHECK(test, builds_when_still(3, 256, "n:desc") <= 6);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void check_first_rows(ctest_t *test, const uint32_t *first) {
    for (uint32_t i = 0; i < sdk_child_count(0); i++) {
        SdkNode table = sdk_child(0, i);
        CHECK_EQ_U64(test, table_data_row(table, 0), first[i]);
        CHECK_EQ_U64(test, table_data_row(table, 1), first[i] == 0 ? 1 : first[i] - 1);
    }
}

static void kept_orders_move_together(ctest_t *test) {
    static const uint32_t before[] = {99, 99, 99, 99, 99};
    static const uint32_t after[] = {99, 0, 99, 49, 99};
    open_tables(5, 100, "n:desc");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    check_first_rows(test, before);
    scene_text(2, table_data_grid_sort, "");
    scene_text(4, table_data_grid_filter, "n:le:49");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    check_first_rows(test, after);
    CHECK_EQ_U64(test, table_row_count(sdk_child(0, 3)), 50);
    CHECK_EQ_U64(test, builds_of_three_passes(), 0);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void tables_that_left_make_room(ctest_t *test) {
    static const uint32_t later[] = {6, 7, 8};
    static const uint32_t first[] = {99, 99, 99};
    open_tables(8, 100, "n:desc");
    scene_children(0, (const uint32_t[]){1, 2, 3, 4, 5}, 5);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    one_pass();
    scene_children(0, later, 3);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    check_first_rows(test, first);
    CHECK_EQ_U64(test, builds_of_three_passes(), 0);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void scene_viewport(void) {
    RecordsWriter writer;
    RecordsViewport *record = scene_start(&writer, records_kind_viewport);
    record->width = view_width;
    record->height = view_height;
    record->scale = view_scale;
    scene_apply(&writer);
}

static void scene_typed(uint32_t slot, const char *name, const char *type_name) {
    RecordsWriter writer;
    RecordsComponent *record = scene_start(&writer, records_kind_component);
    record->surface = 0;
    record->component = slot;
    record->catalog = basic_catalog_slot;
    record->type = RECORDS_NONE;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    scene_apply(&writer);
}

static void scene_pointer(uint32_t phase, uint32_t buttons) {
    RecordsWriter writer;
    RecordsPointer *record = scene_start(&writer, records_kind_pointer);
    record->phase = phase;
    record->pos_x = press_across * press_scale;
    record->pos_y = press_down * press_scale;
    record->buttons = buttons;
    record->time = scene_sequence;
    scene_apply(&writer);
}

static void scene_frame(void) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static void data_field(uint32_t row, char field, uint32_t number) {
    char path[16] = "/rows/0/n";
    RecordsWriter writer;
    path[6] = (char)('0' + row % 10);
    path[8] = field;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_number;
    record->number = number;
    record->path = records_writer_tail(&writer, path, 9);
    scene_apply(&writer);
}

static void open_filter_rows(void) {
    RecordsWriter writer;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_array;
    record->path = records_writer_tail(&writer, "/rows", 5);
    scene_apply(&writer);
    for (uint32_t i = 0; i < row_five; i++) {
        data_field(i, 'n', i);
        data_field(i, 'm', i % 2);
    }
}

static void add_second_column(void) {
    uint32_t columns[2] = {first_column + 1, extra_column};
    scene_component(extra_column, scene_catalog_slot, table_data_column, "m");
    scene_text(extra_column, table_data_column_field, "m");
    scene_number(extra_column, table_data_column_type, table_data_column_type_number);
    scene_children(2, columns, 2);
    scene_text(2, table_data_grid_filter, "m:eq:1");
}

static void press_before_frame_keeps_new_filter(ctest_t *test) {
    uint32_t tables[2] = {1, 2};
    scene_open();
    scene_viewport();
    open_filter_rows();
    scene_component(0, basic_catalog_slot, RECORDS_NONE, "root");
    for (uint32_t i = 0; i < 2; i++) {
        open_table(i);
        scene_number(i + 1, table_data_grid_selection_mode, mode_multiple);
    }
    scene_children(0, tables, 2);
    for (uint32_t i = 0; i < 3; i++) {
        scene_frame();
    }
    add_second_column();
    scene_pointer(records_pointer_down, 1);
    scene_frame();
    scene_pointer(records_pointer_up, 0);
    for (uint32_t i = 0; i < 10; i++) {
        scene_frame();
    }
    CHECK_EQ_U64(test, table_row_count(sdk_child(0, 1)), 2);
    CHECK_EQ_U64(test, table_data_row(sdk_child(0, 1), 0), 1);
    CHECK_EQ_U64(test, table_data_row(sdk_child(0, 1), 1), 3);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void open_tab_pair(uint32_t first_slot, uint32_t tab_slot, const char *name) {
    uint32_t pair[2] = {first_slot + 1, first_slot + 2};
    scene_typed(tab_slot, name, "Column");
    for (uint32_t i = 0; i < 2; i++) {
        open_table(first_slot + i);
        scene_text(first_slot + i + 1, table_data_grid_sort, "n:desc");
    }
    scene_children(tab_slot, pair, 2);
}

static void open_tabbed_tables(void) {
    uint32_t tabs[2] = {extra_column, extra_column + 1};
    scene_open();
    scene_viewport();
    open_rows(row_full);
    scene_typed(0, "root", "Tabs");
    open_tab_pair(0, extra_column, "tab1");
    open_tab_pair(2, extra_column + 1, "tab2");
    scene_children(0, tabs, 2);
}

static void show_tab(uint32_t tab_slot) {
    scene_frame();
    sdk_set_state(0, (tab_slot + 1) << tab_shift);
}

static void hidden_tab_tables_make_room(ctest_t *test) {
    uint32_t before = 0;
    open_tabbed_tables();
    show_tab(extra_column);
    for (uint32_t i = 0; i < 3; i++) {
        scene_frame();
    }
    show_tab(extra_column + 1);
    for (uint32_t i = 0; i < tab_settle; i++) {
        scene_frame();
    }
    before = table_view_builds();
    for (uint32_t i = 0; i < 3; i++) {
        scene_frame();
    }
    CHECK_EQ_U64(test, table_view_builds() - before, 0);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void touch_others(uint32_t count) {
    static const uint32_t others[] = {1, 2, 3, 5};
    for (uint32_t i = 0; i < count; i++) {
        (void)table_row_count(sdk_child(0, others[i % 4]));
    }
}

static void shown_table_survives_many_touches(ctest_t *test) {
    uint32_t before = 0;
    open_tables(6, row_small, "n:desc");
    scene_viewport();
    scene_frame();
    (void)table_row_count(sdk_child(0, 0));
    touch_others(touch_rounds * 2);
    before = table_view_builds();
    (void)table_row_count(sdk_child(0, 4));
    (void)table_row_count(sdk_child(0, 0));
    CHECK_EQ_U64(test, table_view_builds() - before, 1);
    CHECK_EQ_U64(test, scene_failures, 0);
}

CTEST_SUITE("table_kept",
            { "five_tables_are_built_once", five_tables_are_built_once },
            { "a_table_too_many_leaves_the_others_kept", a_table_too_many_leaves_the_others_kept },
            { "kept_orders_move_together", kept_orders_move_together },
            { "tables_that_left_make_room", tables_that_left_make_room },
            { "press_before_frame_keeps_new_filter", press_before_frame_keeps_new_filter },
            { "hidden_tab_tables_make_room", hidden_tab_tables_make_room },
            { "shown_table_survives_many_touches", shown_table_survives_many_touches })
