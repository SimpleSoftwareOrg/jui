#include "ctest/ctest.h"
#include "packages/table/table.h"
#include "packages/table/src/parts.h"

#include <stdio.h>
#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/editing.h"
#include "core/sdk/sdk.h"
#include "records/records.h"

enum {
    scene_bytes = 32768,
    basic_catalog_slot = 0,
    scene_catalog_slot = 1,
    large_rows = 10000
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
    record->catalog = slot; record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, identifier, (uint32_t)strlen(identifier));
    scene_apply(&writer);
}
static void scene_surface(void) {
    RecordsWriter writer;
    RecordsSurfaceCreate *record = scene_start(&writer, records_kind_surface_create);
    record->surface = 0; record->catalog = scene_catalog_slot;
    record->surface_id = records_writer_tail(&writer, "main", 4);
    scene_apply(&writer);
}
static void scene_open(void) {
    static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
    scene_sequence = 1; scene_failures = 0;
    jui_engine_init(&engine);
    scene_catalog(basic_catalog_slot, basic_id, 0);
    scene_catalog(scene_catalog_slot, table_id, table_package()->catalog_hash);
    scene_failures += jui_engine_register(&engine, table_package()) != jui_package_ok ? 1 : 0;
    scene_surface();
}
static void scene_window(uint32_t width, uint32_t height) {
    RecordsWriter writer;
    RecordsViewport *record = scene_start(&writer, records_kind_viewport);
    record->width = width; record->height = height; record->scale = jui_scale_unit;
    scene_apply(&writer);
}
typedef struct { uint32_t slot, key, value; const char *text; double number; } SceneProp;
static void scene_component_named(uint32_t slot, uint32_t type, const char *name, const char *type_name) {
    RecordsWriter writer;
    RecordsComponent *record = scene_start(&writer, records_kind_component);
    record->surface = 0; record->component = slot; record->catalog = type_name[0] != 0 ? basic_catalog_slot : scene_catalog_slot; record->type = type;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    scene_apply(&writer);
}
static void scene_component(uint32_t slot, uint32_t type, const char *name) { scene_component_named(slot, type, name, ""); }
static void scene_property(const SceneProp *prop) {
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0; record->component = prop->slot; record->key = prop->key; record->value = prop->value; record->number = prop->number;
    if (prop->text != 0) { record->text = records_writer_tail(&writer, prop->text, (uint32_t)strlen(prop->text)); }
    scene_apply(&writer);
}
static void scene_property_text(uint32_t slot, uint32_t key, const char *text) {
    SceneProp prop = {slot, key, records_value_string, text, 0};
    scene_property(&prop);
}
static void scene_property_number(uint32_t slot, uint32_t key, double number) {
    SceneProp prop = {slot, key, records_value_number, 0, number};
    scene_property(&prop);
}
static void scene_grid(uint32_t slot, const char *name) {
    uint8_t program[64];
    scene_component(slot, table_data_grid, name);
    records_program_reset(&scene_program);
    records_program_text(&scene_program, records_op_path, (const uint8_t *)"/rows", 5);
    uint32_t length = records_program_finish(&scene_program, program, sizeof program);
    RecordsWriter writer;
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0; record->component = slot; record->key = table_data_grid_rows; record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    scene_apply(&writer);
}
static void scene_children(uint32_t parent, const uint32_t *children, uint32_t count) {
    RecordsWriter writer;
    RecordsChildren *record = scene_start(&writer, records_kind_children);
    record->surface = 0; record->component = parent; record->key = RECORDS_NONE; record->template = RECORDS_NONE; record->count = count;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->list = records_writer_tail(&writer, children, count * (uint32_t)sizeof children[0]);
    scene_apply(&writer);
}
static void scene_data_raw(const char *path, uint32_t value, const char *text, double number) {
    RecordsWriter writer;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0; record->value = value; record->number = number;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    if (text != 0) { record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text)); }
    scene_apply(&writer);
}
static void scene_data(const char *path, const char *text) { scene_data_raw(path, text != 0 ? records_value_string : records_value_array, text, 0); }
static void scene_data_number(const char *path, double number) { scene_data_raw(path, records_value_number, 0, number); }
static void scene_window_array(const char *path, uint32_t length) { scene_data_raw(path, records_value_array, 0, (double)length); }
static void scene_column(uint32_t slot, const char *name, const char *field, const char *title) {
    scene_component(slot, table_data_column, name);
    scene_property_text(slot, table_data_column_field, field);
    scene_property_text(slot, table_data_column_title, title);
}
static void scene_two_rows(void) {
    scene_data("/rows", 0);
    scene_data("/rows/0/id", "r0"); scene_data("/rows/0/a", "Alpha"); scene_data("/rows/0/b", "Beta"); scene_data("/rows/0/c", "Gamma");
    scene_data("/rows/1/id", "r1"); scene_data("/rows/1/a", "One"); scene_data("/rows/1/b", "Two"); scene_data("/rows/1/c", "Three");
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
static const JuiDraw *draw_matching(const char *expected) { return draw_matching_index(expected, 0); }

static uint32_t col_width(uint32_t index) {
    return table_column_width(sdk_child(0, index));
}

static uint32_t col_left(uint32_t index) {
    return sdk_left(engine.frame.point[sdk_child(0, index)]);
}

static void send_drag(uint32_t column, uint32_t width) {
    table_package()->components[table_data_column].event(column, sdk_event_drag, sdk_point(width, 10));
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
static void send_tap(uint32_t left, uint32_t top) {
    send_pointer(records_pointer_down, left, top);
    send_pointer(records_pointer_up, left, top);
}

static void the_shares_fill_the_width(ctest_t *test) {
    static const uint32_t children[] = {1, 2, 3};
    static const uint32_t widths[] = {320, 321, 322, 480, 777, 1000, 1023, 1280, 1599, 1600};
    scene_open();
    scene_two_rows();
    scene_grid(0, "root");
    scene_column(1, "c1", "a", "A");
    scene_column(2, "c2", "b", "B");
    scene_column(3, "c3", "c", "C");
    scene_property_number(1, sdk_slot_weight, 1);
    scene_property_number(2, sdk_slot_weight, 1);
    scene_property_number(3, sdk_slot_weight, 1);
    scene_children(0, children, 3);
    CHECK_EQ_U64(test, scene_failures, 0);
    for (uint32_t i = 0; i < sizeof widths / sizeof widths[0]; i++) {
        scene_window(widths[i], 300);
        jui_engine_frame(&engine);
        jui_frame_enter(&engine);
        uint32_t sum = col_width(0) + col_width(1) + col_width(2);
        CHECK_EQ_U64(test, sum, widths[i]);
        CHECK(test, col_width(0) >= 48);
        CHECK(test, col_width(1) >= 48);
        CHECK(test, col_width(2) >= 48);
    }
}

static void fill_window_rows(uint32_t offset, const char *word, double amount) {
    scene_window_array("/rows", large_rows);
    for (uint32_t i = 0; i < 40; i++) {
        char path[64];
        snprintf(path, sizeof path, "/rows/%u/id", offset + i);
        scene_data_number(path, (double)(offset + i));
        snprintf(path, sizeof path, "/rows/%u/a", offset + i);
        scene_data(path, word);
        snprintf(path, sizeof path, "/rows/%u/b", offset + i);
        scene_data(path, word);
        snprintf(path, sizeof path, "/rows/%u/c", offset + i);
        scene_data_number(path, amount + (double)i);
    }
}

static void setup_scroll_grid(void) {
    static const uint32_t children[] = {1, 2, 3};
    scene_open();
    scene_window(600, 300);
    fill_window_rows(0, "short", 1.0);
    scene_grid(0, "root");
    scene_column(1, "c1", "a", "Name");
    scene_column(2, "c2", "b", "Note");
    scene_column(3, "c3", "c", "Amount");
    scene_property_number(1, sdk_slot_weight, 2);
    scene_property_number(2, sdk_slot_weight, 1);
    scene_property_number(3, table_data_column_type, table_data_column_type_number);
    scene_property_number(3, sdk_slot_weight, 1);
    scene_children(0, children, 3);
}

static void scrolling_moves_no_column(ctest_t *test) {
    char long_word[120];
    uint32_t starts[] = {1000, 5000, 9950, 0};
    setup_scroll_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t width0 = col_width(0);
    uint32_t width1 = col_width(1);
    uint32_t width2 = col_width(2);
    uint32_t left1 = col_left(1);
    uint32_t left2 = col_left(2);
    memset(long_word, 'W', 100);
    long_word[100] = 0;
    for (uint32_t step = 0; step < sizeof starts / sizeof starts[0]; step++) {
        fill_window_rows(starts[step], starts[step] > 0 ? long_word : "tiny", starts[step] > 0 ? 999999999.0 : 1.0);
        jui_engine_frame(&engine);
        jui_frame_enter(&engine);
        table_package()->components[table_data_grid].event(0, sdk_event_rows, starts[step]);
        jui_engine_frame(&engine);
        jui_frame_enter(&engine);
        CHECK_EQ_U64(test, col_width(0), width0);
        CHECK_EQ_U64(test, col_width(1), width1);
        CHECK_EQ_U64(test, col_width(2), width2);
        CHECK_EQ_U64(test, col_left(1), left1);
        CHECK_EQ_U64(test, col_left(2), left2);
    }
}

static void setup_fixed_grid(void) {
    static const uint32_t children[] = {1, 2, 3};
    scene_open();
    scene_two_rows();
    scene_grid(0, "root");
    scene_column(1, "c1", "a", "Agent");
    scene_column(2, "c2", "b", "Hand");
    scene_column(3, "c3", "c", "Free");
    scene_property_number(1, table_data_column_width, 120);
    scene_property_number(1, sdk_slot_weight, 5);
    scene_property_number(2, sdk_slot_weight, 1);
    scene_property_number(3, sdk_slot_weight, 1);
    scene_children(0, children, 3);
    scene_window(600, 300);
}

static void a_width_by_hand_or_by_the_agent_wins(ctest_t *test) {
    setup_fixed_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, col_width(0), 120);
    CHECK_EQ_U64(test, col_width(1), 240);
    CHECK_EQ_U64(test, col_width(2), 240);
    send_drag(sdk_child(0, 1), 180);
    scene_window(900, 300);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, col_width(0), 120);
    CHECK_EQ_U64(test, col_width(1), 180);
    CHECK_EQ_U64(test, col_width(2), 600);
    scene_window(420, 300);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, col_width(0), 120);
    CHECK_EQ_U64(test, col_width(1), 180);
    CHECK_EQ_U64(test, col_width(2), 120);
}

static void setup_priority_grid(void) {
    static const uint32_t children[] = {1, 2, 3, 4};
    scene_open();
    scene_two_rows();
    scene_grid(0, "root");
    scene_column(1, "c1", "a", "Keep");
    scene_column(2, "c2", "b", "Mid");
    scene_column(3, "c3", "c", "Drop1");
    scene_column(4, "c4", "a", "Drop2");
    scene_property_number(1, table_data_column_width, 100);
    scene_property_number(1, table_data_column_priority, 1);
    scene_property_number(2, table_data_column_width, 100);
    scene_property_number(2, table_data_column_priority, 2);
    scene_property_number(3, table_data_column_width, 100);
    scene_property_number(3, table_data_column_priority, 5);
    scene_property_number(4, table_data_column_width, 100);
    scene_property_number(4, table_data_column_priority, 9);
    scene_children(0, children, 4);
    scene_window(320, 300);
}

static void check_widen_and_narrow(ctest_t *test) {
    scene_window(600, 300);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK(test, draw_matching("Drop1") != 0);
    CHECK(test, draw_matching("Drop2") != 0);
    CHECK(test, draw_matching("2 more") == 0);
    scene_window(320, 300);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK(test, draw_matching("2 more") != 0);
}

static void check_expanded(ctest_t *test, const JuiDraw *more) {
    if (more != 0) {
        send_tap(sdk_left(more->point) + 4, sdk_top(more->point) + 4);
    }
    jui_frame_enter(&engine);
    CHECK(test, draw_matching("2 more") == 0);
    CHECK(test, !table_column_hidden(0, 2));
    CHECK(test, !table_column_hidden(0, 3));
    CHECK(test, table_skip_limit(0) > 0);
}

static void the_least_important_goes_first(ctest_t *test) {
    setup_priority_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK(test, draw_matching("Keep") != 0);
    CHECK(test, draw_matching("Mid") != 0);
    CHECK(test, draw_matching("Drop1") == 0);
    CHECK(test, draw_matching("Drop2") == 0);
    const JuiDraw *more = draw_matching("2 more");
    CHECK(test, more != 0);
    check_expanded(test, more);
    check_widen_and_narrow(test);
}

static void min_width_is_respected(ctest_t *test) {
    static const uint32_t children[] = {1, 2};
    scene_open();
    scene_two_rows();
    scene_grid(0, "root");
    scene_column(1, "c1", "a", "Small");
    scene_column(2, "c2", "b", "Big");
    scene_property_number(1, sdk_slot_weight, 1);
    scene_property_number(1, table_data_column_min_width, 140);
    scene_property_number(2, sdk_slot_weight, 9);
    scene_children(0, children, 2);
    scene_window(400, 300);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, col_width(0), 140);
    CHECK_EQ_U64(test, col_width(1), 260);
}

static void scene_root_column(uint32_t slot, const char *name) { scene_component_named(slot, 0, name, "Column"); }

static void scene_four_cols(uint32_t grid, uint32_t base, const char *name, const uint32_t *priorities) {
    static const char *const titles[] = {"Keep", "Mid", "Drop1", "Drop2"};
    uint32_t children[4];
    char col_name[16];
    scene_grid(grid, name);
    for (uint32_t i = 0; i < 4; i++) {
        children[i] = base + i;
        snprintf(col_name, sizeof col_name, "%s_%u", name, i);
        scene_column(base + i, col_name, i == 1 ? "b" : (i == 2 ? "c" : "a"), priorities != 0 ? titles[i] : "Col");
        if (priorities != 0) {
            scene_property_number(base + i, table_data_column_width, 100);
            scene_property_number(base + i, table_data_column_priority, (double)priorities[i]);
        } else {
            scene_property_number(base + i, sdk_slot_weight, 1);
            scene_property_number(base + i, table_data_column_min_width, 200);
        }
    }
    scene_children(grid, children, 4);
}

static void line2_draws_second_line(ctest_t *test) {
    static const uint32_t children[] = {1, 2};
    scene_open();
    scene_two_rows();
    scene_grid(0, "root");
    scene_column(1, "c1", "a", "Item");
    scene_column(2, "c2", "c", "Other");
    scene_property_text(1, table_data_column_line2, "b");
    scene_children(0, children, 2);
    scene_window(400, 300);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    const JuiDraw *first = draw_matching("Alpha");
    const JuiDraw *second = draw_matching("Beta");
    CHECK(test, first != 0);
    CHECK(test, second != 0);
    if (first != 0 && second != 0) {
        CHECK(test, sdk_top(second->point) > sdk_top(first->point));
    }
}

static void two_grids_press_first(ctest_t *test) {
    static const uint32_t roots[] = {1, 6}, priorities[] = {1, 2, 5, 9};
    scene_open(); scene_two_rows(); scene_root_column(0, "root");
    scene_four_cols(1, 2, "g1", priorities); scene_four_cols(6, 7, "g2", priorities);
    scene_children(0, roots, 2); scene_window(320, 400);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    const JuiDraw *first_more = draw_matching_index("2 more", 0), *second_more = draw_matching_index("2 more", 1);
    CHECK(test, first_more != 0); CHECK(test, second_more != 0);
    if (first_more != 0) { send_tap(sdk_left(first_more->point) + 4, sdk_top(first_more->point) + 4); }
    jui_frame_enter(&engine);
    CHECK(test, sdk_word(1, 0) != 0); CHECK(test, sdk_word(6, 0) == 0);
    CHECK(test, draw_matching_index("2 more", 0) != 0); CHECK(test, draw_matching_index("2 more", 1) == 0);
}
static void two_grids_sideways_scroll(ctest_t *test) {
    static const uint32_t roots[] = {1, 6};
    scene_open(); scene_two_rows(); scene_root_column(0, "root");
    scene_four_cols(1, 2, "g1", 0); scene_four_cols(6, 7, "g2", 0);
    scene_children(0, roots, 2); scene_window(420, 400);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t handled = table_package()->components[table_data_grid].event(1, sdk_event_key, sdk_key_right);
    CHECK_EQ_U64(test, handled, 1);
    CHECK_EQ_U64(test, table_column_skip(1), 1);
}

static void arrow_right_expands_more(ctest_t *test) {
    setup_priority_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK(test, draw_matching("2 more") != 0);
    uint32_t handled = table_package()->components[table_data_grid].event(0, sdk_event_key, sdk_key_right);
    CHECK_EQ_U64(test, handled, 1);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK(test, draw_matching("2 more") == 0);
    CHECK(test, !table_column_hidden(0, 2));
    CHECK(test, !table_column_hidden(0, 3));
    CHECK(test, table_skip_limit(0) > 0);
}

static void line2_number_keeps_height(ctest_t *test) {
    static const uint32_t children[] = {1, 2};
    scene_open();
    scene_two_rows();
    scene_grid(0, "root");
    scene_column(1, "c1", "a", "Item");
    scene_column(2, "c2", "c", "Count");
    scene_property_number(2, table_data_column_type, table_data_column_type_number);
    scene_property_text(2, table_data_column_line2, "b");
    scene_children(0, children, 2);
    scene_window(400, 300);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, table_body_height(0), table_row_height());
}

CTEST_SUITE("table_shares",
            { "the_shares_fill_the_width", the_shares_fill_the_width },
            { "scrolling_moves_no_column", scrolling_moves_no_column },
            { "a_width_by_hand_or_by_the_agent_wins", a_width_by_hand_or_by_the_agent_wins },
            { "the_least_important_goes_first", the_least_important_goes_first },
            { "min_width_is_respected", min_width_is_respected },
            { "line2_draws_second_line", line2_draws_second_line },
            { "two_grids_press_first", two_grids_press_first },
            { "two_grids_sideways_scroll", two_grids_sideways_scroll },
            { "arrow_right_expands_more", arrow_right_expands_more },
            { "line2_number_keeps_height", line2_number_keeps_height })
