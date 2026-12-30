#include "ctest/ctest.h"
#include "packages/table/src/parts.h"
#include "packages/table/table.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/sdk/sdk.h"
#include "records/records.h"

enum {
    scene_bytes = 32768,
    basic_catalog_slot = 0,
    scene_catalog_slot = 1,
    figure_columns = 6,
    text_column = 7,
    seeded_rows = 7,
    repeated_clauses = 6,
    filter_bytes = 8192,
    clause_room = 64,
    many_clauses = 1000,
    many_columns = 70,
    evals_most = 1500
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

static void data_text(const char *path, const char *text) {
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

static void data_number(const char *path, double number) {
    RecordsWriter writer;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_number;
    record->number = number;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    scene_apply(&writer);
}

static void scene_grid(uint32_t slot, const char *name, const char *filter) {
    scene_component(slot, scene_catalog_slot, table_data_grid, name);
    scene_path(slot, table_data_grid_rows, "/rows");
    scene_text(slot, table_data_grid_filter, filter);
}

static void scene_column(uint32_t slot, const char *name, const char *field, uint32_t type) {
    scene_component(slot, scene_catalog_slot, table_data_column, name);
    scene_text(slot, table_data_column_field, field);
    scene_text(slot, table_data_column_title, field);
    if (type > 0) {
        scene_number(slot, table_data_column_type, (double)type);
    }
}

static void paint_after_frame(uint32_t node) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    table_package()->components[table_data_grid].paint(node, sdk_point(0, 0), sdk_size(400, 300));
}

static char filter_text[filter_bytes];
static uint32_t filter_length;

static void seed_rows(void) {
    static char text[61];
    char path[] = "/rows/0/a";
    memset(text, 'x', sizeof text - 1);
    data_text("/rows", 0);
    for (uint32_t row = 0; row < seeded_rows; row++) {
        path[6] = "0123456"[row];
        for (uint32_t column = 0; column < figure_columns; column++) {
            path[8] = "abcdef"[column];
            data_number(path, row == column + 1 ? 0 : 1);
        }
        path[8] = 't';
        data_text(path, text);
    }
}

static void open_grid(void) {
    static const uint32_t children[] = {1, 2, 3, 4, 5, 6, text_column};
    char name[] = "a";
    scene_open();
    seed_rows();
    scene_grid(0, "root", "");
    for (uint32_t column = 0; column < figure_columns; column++) {
        name[0] = "abcdef"[column];
        scene_column(column + 1, name, name, table_data_column_type_number);
    }
    scene_column(text_column, "t", "t", table_data_column_type_text);
    scene_children(0, children, text_column);
}

static uint32_t rows_with(uint32_t slot, const char *text) {
    scene_text(0, slot, text);
    paint_after_frame(0);
    return table_row_count(0);
}

static void put_text(const char *text, uint32_t length) {
    memcpy(filter_text + filter_length, text, length);
    filter_length += length;
    filter_text[filter_length] = 0;
}

static void put_long_clause(uint32_t letters) {
    static char text[512];
    memset(text, 'x', letters);
    put_text("t:contains:", 11);
    put_text(text, letters);
    put_text(",", 1);
}

static void every_clause_of_a_filter_hides_its_row(ctest_t *test) {
    static const char filter[] = "a:eq:1,b:eq:1,c:eq:1,d:eq:1,e:eq:1,f:eq:1";
    char part[sizeof filter];
    open_grid();
    for (uint32_t count = 1; count <= figure_columns; count++) {
        memcpy(part, filter, sizeof part);
        part[count * 7 - 1] = 0;
        CHECK_EQ_U64(test, rows_with(table_data_grid_filter, part), seeded_rows - count);
    }
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void clauses_past_the_first_256_bytes_count_wherever_one_is_cut(ctest_t *test) {
    open_grid();
    for (uint32_t letters = 20; letters <= 60; letters++) {
        filter_length = 0;
        for (uint32_t i = 0; i < repeated_clauses; i++) {
            put_long_clause(letters);
        }
        put_text("e:eq:1,f:eq:1", 13);
        CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), seeded_rows - 2);
        filter_text[filter_length - 1] = '0';
        CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), 1);
        CHECK_EQ_U64(test, table_data_row(0, 0), figure_columns);
    }
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void a_clause_longer_than_the_room_shows_no_row(ctest_t *test) {
    open_grid();
    for (uint32_t letters = 230; letters <= 300; letters++) {
        filter_length = 0;
        put_long_clause(letters);
        put_text("a:eq:1", 6);
        CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), 0);
        CHECK(test, table_filter_empty(0));
    }
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void put_field(uint32_t letters) {
    static char text[640];
    memset(text, 'q', letters);
    put_text(text, letters);
}

static void scene_window(void) {
    RecordsWriter writer;
    RecordsViewport *viewport = scene_start(&writer, records_kind_viewport);
    viewport->width = 400;
    viewport->height = 300;
    viewport->scale = jui_scale_unit;
    scene_apply(&writer);
}

static bool words_on_screen(const char *expected) {
    uint32_t length = (uint32_t)strlen(expected);
    bool found = false;
    jui_engine_frame(&engine);
    for (uint32_t i = 0; !found && i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        JuiBytes words = jui_frame_words(&engine.frame, draw);
        found = draw->kind == jui_draw_text && words.length == length && memcmp(words.bytes, expected, length) == 0;
    }
    return found;
}

static void put_clauses(const char *clause, uint32_t count) {
    filter_length = 0;
    for (uint32_t i = 0; i < count; i++) {
        put_text(",", i > 0 ? 1 : 0);
        put_text(clause, (uint32_t)strlen(clause));
    }
}

static void sixty_four_clauses_count_and_one_more_shows_no_row(ctest_t *test) {
    open_grid();
    scene_window();
    put_clauses("a:ge:0", clause_room);
    CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), seeded_rows);
    filter_text[filter_length - 1] = '1';
    CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), seeded_rows - 1);
    CHECK(test, !table_filter_empty(0));
    put_clauses("a:ge:0", clause_room + 1);
    CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), 0);
    CHECK(test, table_filter_empty(0));
    CHECK(test, words_on_screen("No rows for this filter"));
    put_clauses("a:contains:0,z:eq:1", many_clauses / 4);
    CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), seeded_rows);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static uint32_t evals_with(uint32_t slot, const char *text) {
    scene_text(0, slot, text);
    uint32_t before = engine.frame.text_evals;
    paint_after_frame(0);
    return engine.frame.text_evals - before;
}

static void a_thousand_clauses_cost_a_bounded_number_of_reads(ctest_t *test) {
    open_grid();
    put_clauses("t:asc", many_clauses);
    CHECK(test, evals_with(table_data_grid_sort, filter_text) <= evals_most);
    CHECK_EQ_U64(test, table_row_count(0), seeded_rows);
    CHECK(test, evals_with(table_data_grid_sort, "") <= evals_most);
    put_clauses("a:ge:0", many_clauses);
    CHECK(test, evals_with(table_data_grid_filter, filter_text) <= evals_most);
    data_number("/other", 1);
    CHECK(test, evals_with(table_data_grid_empty_text, "none") <= evals_most);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void the_rest_of_a_cut_clause_is_no_clause(ctest_t *test) {
    open_grid();
    for (uint32_t letters = 200; letters <= 600; letters++) {
        filter_length = 0;
        put_field(letters);
        put_text("a:eq:0:eq:1,b:eq:1", 18);
        CHECK_EQ_U64(test, rows_with(table_data_grid_filter, filter_text), seeded_rows - 1);
        CHECK_EQ_U64(test, table_data_row(0, 1), 1);
    }
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void every_clause_of_a_sort_orders_the_rows(ctest_t *test) {
    static const uint32_t expected[seeded_rows] = {0, 6, 5, 4, 3, 2, 1};
    open_grid();
    CHECK_EQ_U64(test, rows_with(table_data_grid_sort, "t:asc,a:desc,b:desc,c:desc,d:desc,e:desc,f:desc"), seeded_rows);
    for (uint32_t row = 0; row < seeded_rows; row++) {
        CHECK_EQ_U64(test, table_data_row(0, row), expected[row]);
    }
    CHECK_EQ_U64(test, scene_failures, 0);
}

static uint32_t many_names(char *names, uint32_t capacity, const char *order) {
    uint32_t length = 0;
    for (uint32_t i = 0; i < many_columns && length + 8 < capacity; i++) {
        names[length++] = 'c';
        names[length++] = (char)('0' + i / 10);
        names[length++] = (char)('0' + i % 10);
        memcpy(names + length, order, 5);
        length += 5;
    }
    names[length - 1] = 0;
    return length;
}

static void open_wide_grid(void) {
    static uint32_t children[many_columns];
    char name[] = "c00";
    scene_open();
    data_text("/rows", 0);
    scene_grid(0, "root", "");
    for (uint32_t i = 0; i < many_columns; i++) {
        name[1] = (char)('0' + i / 10);
        name[2] = (char)('0' + i % 10);
        scene_column(i + 1, name, name, table_data_column_type_number);
        children[i] = i + 1;
    }
    scene_children(0, children, many_columns);
}

static void columns_past_the_sixty_fourth_sort_and_are_seen_to_change(ctest_t *test) {
    open_wide_grid();
    data_number("/rows/0/c68", 1);
    data_number("/rows/1/c68", 1);
    data_number("/rows/0/c69", 2);
    data_number("/rows/1/c69", 1);
    CHECK_EQ_U64(test, rows_with(table_data_grid_sort, "c68:asc,c69:asc"), 2);
    CHECK_EQ_U64(test, table_data_row(0, 0), 1);
    data_number("/rows/1/c69", 3);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void the_first_sixty_four_columns_of_a_sort_count(ctest_t *test) {
    static char names[many_columns * 8 + 1];
    open_wide_grid();
    data_number("/rows/0/c63", 1);
    data_number("/rows/1/c63", 1);
    data_number("/rows/0/c64", 2);
    data_number("/rows/1/c64", 1);
    CHECK_EQ_U64(test, many_names(names, sizeof names, ":asc,"), many_columns * 8);
    CHECK_EQ_U64(test, rows_with(table_data_grid_sort, names), 2);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    data_number("/rows/0/c63", 2);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), 1);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static uint32_t sort_after_press(uint32_t modifiers) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    engine.input_modifiers = modifiers;
    table_package()->components[table_data_column].event(sdk_child(0, 0), sdk_event_release, 1);
    engine.input_modifiers = 0;
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    return sdk_text_length(0, table_data_grid_sort);
}

static uint32_t sort_pressed(const char *clause, uint32_t count) {
    put_clauses(clause, count);
    data_text("/sort", filter_text);
    return sort_after_press(sdk_modifier_shift);
}

static void a_press_with_shift_loses_no_clause_of_a_long_sort(ctest_t *test) {
    open_grid();
    scene_path(0, table_data_grid_sort, "/sort");
    CHECK_EQ_U64(test, sort_pressed("b:asc", 1), 11);
    CHECK_EQ_U64(test, sort_pressed("b:asc", 60), filter_length);
    CHECK_EQ_U64(test, sort_after_press(0), 5);
    CHECK_EQ_U64(test, sort_pressed("жжжжжжжжжжжжжжжжжжжж:asc", 7), 174);
    CHECK_EQ_U64(test, filter_length, 314);
    CHECK_EQ_U64(test, scene_failures, 0);
}

static void a_refused_press_leaves_no_mark_behind(ctest_t *test) {
    static const uint32_t counts[] = {60, 42};
    open_grid();
    scene_path(0, table_data_grid_sort, "/sort");
    for (uint32_t i = 0; i < 2; i++) {
        CHECK_EQ_U64(test, sort_pressed("b:asc", counts[i]), filter_length);
        data_text("/sort", "");
        paint_after_frame(0);
        CHECK_EQ_U64(test, table_sort_mark(sdk_child(0, 0)), table_sort_none);
    }
    CHECK_EQ_U64(test, scene_failures, 0);
}

static TableBytes bytes_of(const char *text) {
    TableBytes bytes = {(const uint8_t *)text, (uint32_t)strlen(text)};
    return bytes;
}

static void a_fifth_sorted_column_keeps_its_mark_and_its_place(ctest_t *test) {
    static const char four[] = "a:asc,b:asc,c:asc,d:asc";
    static const char five[] = "a:asc,b:asc,c:asc,d:asc,e:desc";
    static const char turned[] = "a:desc,b:asc,c:asc,d:asc,e:desc";
    uint8_t out[64];
    TableText text = {out, 0, sizeof out};
    TableSortEdit adds = {bytes_of("e"), table_sort_down, true};
    TableSortEdit turns = {bytes_of("a"), table_sort_down, true};
    CHECK(test, table_sort_edit(bytes_of(four), adds, &text));
    CHECK_EQ_MEM(test, out, text.length, five, sizeof five - 1);
    CHECK_EQ_U64(test, table_sort_state(bytes_of(five), bytes_of("e")), table_sort_down);
    CHECK(test, table_sort_edit(bytes_of(five), turns, &text));
    CHECK_EQ_MEM(test, out, text.length, turned, sizeof turned - 1);
}

CTEST_SUITE("table_clauses",
            { "every_clause_of_a_filter_hides_its_row", every_clause_of_a_filter_hides_its_row },
            { "clauses_past_the_first_256_bytes_count_wherever_one_is_cut", clauses_past_the_first_256_bytes_count_wherever_one_is_cut },
            { "a_clause_longer_than_the_room_shows_no_row", a_clause_longer_than_the_room_shows_no_row },
            { "every_clause_of_a_sort_orders_the_rows", every_clause_of_a_sort_orders_the_rows },
            { "sixty_four_clauses_count_and_one_more_shows_no_row", sixty_four_clauses_count_and_one_more_shows_no_row },
            { "a_thousand_clauses_cost_a_bounded_number_of_reads", a_thousand_clauses_cost_a_bounded_number_of_reads },
            { "the_rest_of_a_cut_clause_is_no_clause", the_rest_of_a_cut_clause_is_no_clause },
            { "columns_past_the_sixty_fourth_sort_and_are_seen_to_change", columns_past_the_sixty_fourth_sort_and_are_seen_to_change },
            { "the_first_sixty_four_columns_of_a_sort_count", the_first_sixty_four_columns_of_a_sort_count },
            { "a_press_with_shift_loses_no_clause_of_a_long_sort", a_press_with_shift_loses_no_clause_of_a_long_sort },
            { "a_refused_press_leaves_no_mark_behind", a_refused_press_leaves_no_mark_behind },
            { "a_fifth_sorted_column_keeps_its_mark_and_its_place", a_fifth_sorted_column_keeps_its_mark_and_its_place })
