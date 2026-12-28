#include "ctest/ctest.h"
#include "packages/table/table.h"
#include "packages/table/src/parts.h"

#include <stdio.h>
#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/editing.h"
#include "core/frame/identity.h"
#include "core/sdk/sdk.h"
#include "records/records.h"

enum {
    scene_bytes = 32768,
    basic_catalog_slot = 0,
    scene_catalog_slot = 1
};

static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
static JuiEngine engine;
static uint8_t scene_buffer[scene_bytes];
static uint32_t scene_sequence = 1;
static uint32_t scene_failures;
static RecordsProgramWriter scene_program;

static void scene_apply(RecordsWriter *writer) {
    uint32_t length = records_writer_finish(writer);
    scene_failures += jui_engine_apply(&engine, (JuiBytes){scene_buffer, length}) != jui_apply_ok ? 1 : 0;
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

static void scene_surface(void) {
    RecordsWriter writer;
    RecordsSurfaceCreate *record = scene_start(&writer, records_kind_surface_create);
    record->surface = 0;
    record->catalog = scene_catalog_slot;
    record->surface_id = records_writer_tail(&writer, "main", 4);
    scene_apply(&writer);
}

static void scene_open(void) {
    static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
    scene_sequence = 1;
    scene_failures = 0;
    jui_engine_init(&engine);
    scene_catalog(basic_catalog_slot, basic_id, 0);
    scene_catalog(scene_catalog_slot, table_id, table_package()->catalog_hash);
    scene_failures += jui_engine_register(&engine, table_package()) != jui_package_ok ? 1 : 0;
    scene_surface();
}

static void scene_window(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    RecordsViewport *record = scene_start(&writer, records_kind_viewport);
    record->width = width;
    record->height = height;
    record->scale = jui_scale_unit;
    scene_apply(&writer);
}

static void scene_desktop_scroll(void) {
    RecordsWriter writer;
    RecordsPreferences *record = scene_start(&writer, records_kind_preferences);
    record->motion = records_motion_full;
    record->text_scale = 100;
    record->scroll = records_scroll_desktop;
    scene_apply(&writer);
}

static void scene_component_named(uint32_t slot, uint32_t type, const char *name, const char *type_name) {
    RecordsWriter writer;
    RecordsComponent *record = scene_start(&writer, records_kind_component);
    record->surface = 0;
    record->component = slot;
    record->catalog = type_name[0] != 0 ? basic_catalog_slot : scene_catalog_slot;
    record->type = type;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    scene_apply(&writer);
}

static void scene_property_text(uint32_t slot, uint32_t key, const char *text) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    scene_apply(&writer);
}

static void scene_property_number(uint32_t slot, uint32_t key, double number) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_number;
    record->number = number;
    scene_apply(&writer);
}

static void scene_grid(uint32_t slot, const char *name) {
    uint8_t program[64];
    scene_component_named(slot, table_data_grid, name, "");
    records_program_reset(&scene_program);
    records_program_text(&scene_program, records_op_path, (const uint8_t *)"/rows", 5);
    uint32_t length = records_program_finish(&scene_program, program, sizeof program);
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = table_data_grid_rows;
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

static void scene_data(const char *path, const char *text) {
    RecordsWriter writer;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = text != 0 ? records_value_string : records_value_array;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    if (text != 0) {
        record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    }
    scene_apply(&writer);
}

static void scene_column(uint32_t slot, const char *name, const char *field, const char *title) {
    scene_component_named(slot, table_data_column, name, "");
    scene_property_text(slot, table_data_column_field, field);
    scene_property_text(slot, table_data_column_title, title);
}

static void scene_three_rows(void) {
    scene_data("/rows", 0);
    scene_data("/rows/0/id", "r0");
    scene_data("/rows/0/a", "Alpha");
    scene_data("/rows/0/b", "Beta");
    scene_data("/rows/0/c", "Gamma");
    scene_data("/rows/1/id", "r1");
    scene_data("/rows/1/a", "One");
    scene_data("/rows/1/b", "Two");
    scene_data("/rows/1/c", "Three");
    scene_data("/rows/2/id", "r2");
    scene_data("/rows/2/a", "Four");
    scene_data("/rows/2/b", "Five");
    scene_data("/rows/2/c", "Six");
}

static void send_pointer(uint32_t phase, uint32_t left, uint32_t top) {
    RecordsWriter writer;
    RecordsPointer *event = scene_start(&writer, records_kind_pointer);
    event->phase = phase;
    event->pos_x = (int32_t)left * jui_pointer_unit;
    event->pos_y = (int32_t)top * jui_pointer_unit;
    scene_apply(&writer);
    jui_engine_frame(&engine);
}

static bool text_equals(JuiBytes text, const char *expected) {
    uint32_t length = (uint32_t)strlen(expected);
    return text.length == length && memcmp(text.bytes, expected, length) == 0;
}

static const JuiDraw *draw_matching_index(const char *expected, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && text_equals(jui_engine_draw_text(&engine, draw), expected) && seen++ == index) {
            return draw;
        }
    }
    return 0;
}

static uint32_t placed_width_sum(uint32_t grid, uint32_t count) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < count; i++) {
        sum += sdk_width(engine.frame.size[sdk_child(grid, i)]);
    }
    return sum;
}

static void setup_priority_pair(uint32_t grid, uint32_t base, const char *name) {
    static const char *const titles[] = {"Keep", "Mid", "Drop1", "Drop2"};
    static const uint32_t priorities[] = {1, 2, 5, 9};
    uint32_t children[4];
    char col_name[16];
    scene_grid(grid, name);
    scene_property_number(grid, sdk_slot_weight, 1);
    for (uint32_t i = 0; i < 4; i++) {
        children[i] = base + i;
        snprintf(col_name, sizeof col_name, "%s_%u", name, i);
        scene_column(base + i, col_name, i == 1 ? "b" : (i == 2 ? "c" : "a"), titles[i]);
        scene_property_number(base + i, table_data_column_width, 100);
        scene_property_number(base + i, table_data_column_priority, (double)priorities[i]);
    }
    scene_children(grid, children, 4);
}

static void row_two_grids_keep_expanded(ctest_t *test) {
    static const uint32_t roots[] = {1, 6};
    scene_open();
    scene_desktop_scroll();
    scene_three_rows();
    scene_component_named(0, 0, "root", "Row");
    setup_priority_pair(1, 2, "g1");
    setup_priority_pair(6, 7, "g2");
    scene_children(0, roots, 2);
    scene_window(700, 300);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    const JuiDraw *first_more = draw_matching_index("2 more", 0);
    CHECK(test, first_more != 0);
    CHECK(test, draw_matching_index("2 more", 1) != 0);
    if (first_more != 0) {
        send_pointer(records_pointer_down, sdk_left(first_more->point) + 4, sdk_top(first_more->point) + 4);
        send_pointer(records_pointer_up, sdk_left(first_more->point) + 4, sdk_top(first_more->point) + 4);
    }
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    SdkNode first_grid = sdk_child(0, 0);
    SdkNode second_grid = sdk_child(0, 1);
    CHECK(test, sdk_word(first_grid, 0) != 0);
    CHECK(test, sdk_word(second_grid, 0) == 0);
    CHECK(test, draw_matching_index("Drop1", 0) != 0);
    CHECK(test, draw_matching_index("2 more", 0) != 0);
    CHECK(test, draw_matching_index("2 more", 1) == 0);
}

static void setup_long_title_grid(uint32_t grid, uint32_t base, const char *name, double least) {
    static const char long_title[] = "Very Long Column Title";
    uint32_t children[4];
    char col_name[16];
    scene_grid(grid, name);
    for (uint32_t i = 0; i < 4; i++) {
        children[i] = base + i;
        snprintf(col_name, sizeof col_name, "%s_%u", name, i);
        scene_column(base + i, col_name, i == 1 ? "b" : (i == 2 ? "c" : "a"), long_title);
        scene_property_number(base + i, sdk_slot_weight, 1);
        scene_property_number(base + i, table_data_column_min_width, least);
    }
    scene_children(grid, children, 4);
}

static void two_grids_no_height_fill_width(ctest_t *test) {
    static const uint32_t roots[] = {1, 6};
    scene_open();
    scene_desktop_scroll();
    scene_three_rows();
    scene_component_named(0, 0, "root", "Column");
    setup_long_title_grid(1, 2, "g1", 60);
    setup_long_title_grid(6, 7, "g2", 60);
    scene_children(0, roots, 2);
    scene_window(320, 800);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    SdkNode first_grid = sdk_child(0, 0);
    SdkNode second_grid = sdk_child(0, 1);
    CHECK_EQ_U64(test, placed_width_sum(first_grid, 4), 320);
    CHECK_EQ_U64(test, placed_width_sum(second_grid, 4), 320);
}

static void one_grid_keeps_its_height(ctest_t *test) {
    static const uint32_t roots[] = {1};
    scene_open();
    scene_desktop_scroll();
    scene_three_rows();
    scene_component_named(0, 0, "root", "Column");
    setup_long_title_grid(1, 2, "g1", 79);
    scene_children(0, roots, 1);
    scene_window(320, 800);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t first_height = sdk_height(engine.frame.size[sdk_child(0, 0)]);
    CHECK(test, first_height > 0);
    scene_data("/rows/0/a", "Other");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[sdk_child(0, 0)]), first_height);
}

static uint32_t more_button_identity(void) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        if (engine.frame.a11y_rows.rows[i].row == UINT32_MAX) {
            return jui_frame_row_identity(&engine.frame, &engine.frame.a11y_rows.rows[i]);
        }
    }
    return 0;
}

static void screen_reader_opens_the_rest(ctest_t *test) {
    static const uint32_t roots[] = {1};
    scene_open();
    scene_three_rows();
    scene_component_named(0, 0, "root", "Column");
    setup_priority_pair(1, 2, "g1");
    scene_children(0, roots, 1);
    scene_window(320, 300);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    CHECK(test, draw_matching_index("2 more", 0) != 0);
    CHECK(test, draw_matching_index("Drop1", 0) == 0);
    uint32_t button = more_button_identity();
    CHECK(test, jui_engine_a11y_reaches(&engine, button));
    RecordsWriter writer;
    RecordsA11yAction *record = scene_start(&writer, records_kind_a11y_action);
    record->node = button;
    record->action = records_a11y_activate;
    scene_apply(&writer);
    jui_engine_frame(&engine);
    CHECK(test, draw_matching_index("Drop1", 0) != 0);
    CHECK(test, draw_matching_index("2 more", 0) == 0);
}

CTEST_SUITE("table_shares_pair",
            { "row_two_grids_keep_expanded", row_two_grids_keep_expanded },
            { "two_grids_no_height_fill_width", two_grids_no_height_fill_width },
            { "one_grid_keeps_its_height", one_grid_keeps_its_height },
            { "screen_reader_opens_the_rest", screen_reader_opens_the_rest })
