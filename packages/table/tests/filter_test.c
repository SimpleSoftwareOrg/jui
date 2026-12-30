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
    scene_catalog_slot = 1
};

typedef struct {
    uint32_t type;
    const char *filter;
    uint32_t rows;
    bool filtered;
} FitCase;

static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static JuiEngine engine;
static uint8_t scene_buffer[scene_bytes];
static uint32_t scene_sequence = 1;
static uint32_t scene_failures;
static RecordsProgramWriter scene_program;

static const FitCase fit_cases[] = {
    {table_data_column_type_text, "v:contains:op", 2, true},
    {table_data_column_type_text, "v:eq:open", 1, true},
    {table_data_column_type_text, "v:ge:open", 3, false},
    {table_data_column_type_text, "v:le:open", 3, false},
    {table_data_column_type_number, "v:contains:2", 3, false},
    {table_data_column_type_number, "v:eq:20", 1, true},
    {table_data_column_type_number, "v:ge:20", 2, true},
    {table_data_column_type_number, "v:le:20", 2, true},
    {table_data_column_type_money, "v:contains:2", 3, false},
    {table_data_column_type_money, "v:eq:2.50", 1, true},
    {table_data_column_type_money, "v:ge:2.50", 2, true},
    {table_data_column_type_money, "v:le:2.50", 2, true},
    {table_data_column_type_date, "v:contains:06", 3, false},
    {table_data_column_type_date, "v:eq:2026-06-15", 1, true},
    {table_data_column_type_date, "v:ge:2026-06-15", 2, true},
    {table_data_column_type_date, "v:le:2026-06-15", 2, true},
    {table_data_column_type_boolean, "v:contains:tr", 2, false},
    {table_data_column_type_boolean, "v:eq:true", 1, true},
    {table_data_column_type_boolean, "v:ge:true", 2, false},
    {table_data_column_type_boolean, "v:le:false", 2, false},
    {table_data_column_type_enum, "v:contains:op", 3, false},
    {table_data_column_type_enum, "v:eq:open", 1, true},
    {table_data_column_type_enum, "v:ge:open", 3, false},
    {table_data_column_type_enum, "v:le:open", 3, false},
    {99, "v:eq:open", 3, false},
};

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

static void data_flag(const char *path, bool flag) {
    RecordsWriter writer;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_boolean;
    record->number = flag ? 1 : 0;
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

static void seed_typed_rows(uint32_t type) {
    data_text("/rows", 0);
    if (type == table_data_column_type_number) {
        data_number("/rows/0/v", 10);
        data_number("/rows/1/v", 20);
        data_number("/rows/2/v", 30);
    } else if (type == table_data_column_type_money) {
        data_number("/rows/0/v", 100);
        data_number("/rows/1/v", 250);
        data_number("/rows/2/v", 400);
    } else if (type == table_data_column_type_date) {
        data_text("/rows/0/v", "2026-01-10");
        data_text("/rows/1/v", "2026-06-15");
        data_text("/rows/2/v", "2026-12-20");
    } else if (type == table_data_column_type_boolean) {
        data_flag("/rows/0/v", false);
        data_flag("/rows/1/v", true);
    } else {
        data_text("/rows/0/v", "open");
        data_text("/rows/1/v", "stopped");
        data_text("/rows/2/v", "closed");
    }
}

static void scene_filter_grid(uint32_t type, const char *filter) {
    static const uint32_t children[] = {1};
    scene_open();
    seed_typed_rows(type);
    scene_grid(0, "root", filter);
    scene_column(1, "column", "v", type);
    scene_children(0, children, 1);
}

static void seed_state_rows(void) {
    data_text("/rows", 0);
    data_text("/rows/0/id", "r0");
    data_text("/rows/0/state", "open");
    data_text("/rows/1/id", "r1");
    data_text("/rows/1/state", "stopped");
    data_text("/rows/2/id", "r2");
    data_text("/rows/2/state", "closed");
}

static void every_type_and_operator_filters_or_leaves_out(ctest_t *test) {
    for (uint32_t i = 0; i < (uint32_t)(sizeof fit_cases / sizeof fit_cases[0]); i++) {
        scene_filter_grid(fit_cases[i].type, fit_cases[i].filter);
        CHECK_EQ_U64(test, scene_failures, 0);
        paint_after_frame(0);
        CHECK_EQ_U64(test, table_row_count(0), fit_cases[i].rows);
        CHECK_EQ_U64(test, table_filtered(0) ? 1 : 0, fit_cases[i].filtered ? 1 : 0);
    }
}

static void scene_mixed_grid(const char *filter) {
    static const uint32_t children[] = {1, 2, 3, 4};
    scene_open();
    data_text("/rows", 0);
    data_text("/rows/0/name", "alpha");
    data_text("/rows/0/state", "closed");
    data_number("/rows/0/n", 3);
    data_text("/rows/0/day", "2026-01-01");
    data_text("/rows/1/name", "bob");
    data_text("/rows/1/state", "open");
    data_number("/rows/1/n", 3);
    data_text("/rows/1/day", "2026-01-01");
    data_text("/rows/2/name", "alpha");
    data_text("/rows/2/state", "open");
    data_number("/rows/2/n", 1);
    data_text("/rows/2/day", "2026-01-01");
    data_text("/rows/3/name", "alpha");
    data_text("/rows/3/state", "open");
    data_number("/rows/3/n", 2);
    data_text("/rows/3/day", "2026-12-01");
    scene_grid(0, "root", filter);
    scene_column(1, "name_col", "name", table_data_column_type_text);
    scene_column(2, "state_col", "state", table_data_column_type_enum);
    scene_column(3, "num_col", "n", table_data_column_type_number);
    scene_column(4, "day_col", "day", table_data_column_type_date);
    scene_children(0, children, 4);
}

static void dropped_clause_keeps_other_clauses_and_same_field_first(ctest_t *test) {
    scene_mixed_grid("name:contains:a,state:contains:op,n:ge:2,day:le:2026-06-15");
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 1);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    scene_text(0, table_data_grid_filter, "n:ge:2,n:contains:3");
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 3);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    CHECK_EQ_U64(test, table_data_row(0, 1), 1);
    CHECK_EQ_U64(test, table_data_row(0, 2), 3);
}

static void all_dropped_clauses_show_every_row_and_select_all(ctest_t *test) {
    static const uint32_t children[] = {1};
    scene_open();
    seed_state_rows();
    data_text("/selection", 0);
    scene_grid(0, "root", "state:contains:op,state:ge:open");
    scene_text(0, table_data_grid_row_key, "id");
    scene_path(0, table_data_grid_selection, "/selection");
    scene_number(0, table_data_grid_selection_mode, table_data_grid_selection_mode_multiple);
    scene_column(1, "state_col", "state", table_data_column_type_enum);
    scene_children(0, children, 1);
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 3);
    CHECK(test, !table_filtered(0));
    CHECK_EQ_U64(test, table_select_state(0), table_check_off);
    table_select_every(0, true);
    CHECK_EQ_U64(test, sdk_list_count(0, table_data_grid_selection), 3);
    CHECK_EQ_U64(test, table_select_state(0), table_check_on);
    data_text("/rows", 0);
    paint_after_frame(0);
    CHECK(test, !table_filter_empty(0));
}

static void missing_type_is_text_and_type_change_refilters(ctest_t *test) {
    scene_filter_grid(0, "v:contains:op");
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 2);
    CHECK(test, table_filtered(0));
    scene_number(1, table_data_column_type, table_data_column_type_enum);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 3);
    CHECK(test, !table_filtered(0));
    scene_number(1, table_data_column_type, table_data_column_type_text);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 2);
    CHECK(test, table_filtered(0));
}

static void duplicate_field_columns_use_first_column_type(ctest_t *test) {
    static const uint32_t children[] = {1, 2};
    static const uint32_t orders[2][2] = {
        {table_data_column_type_text, table_data_column_type_enum},
        {table_data_column_type_enum, table_data_column_type_text},
    };
    static const uint32_t expected[2] = {2, 3};
    for (uint32_t i = 0; i < 2; i++) {
        scene_open();
        seed_state_rows();
        scene_grid(0, "root", "state:contains:op");
        scene_column(1, "first", "state", orders[i][0]);
        scene_column(2, "second", "state", orders[i][1]);
        scene_children(0, children, 2);
        CHECK_EQ_U64(test, scene_failures, 0);
        paint_after_frame(0);
        CHECK_EQ_U64(test, table_row_count(0), expected[i]);
    }
}

static void two_grids_same_filter_different_types(ctest_t *test) {
    static const uint32_t first_col[] = {3};
    static const uint32_t second_col[] = {4};
    static const uint32_t roots[] = {1, 2};
    scene_open();
    seed_state_rows();
    scene_component(0, basic_catalog_slot, RECORDS_NONE, "root");
    scene_grid(1, "text_grid", "state:contains:op");
    scene_grid(2, "enum_grid", "state:contains:op");
    scene_column(3, "text_col", "state", table_data_column_type_text);
    scene_column(4, "enum_col", "state", table_data_column_type_enum);
    scene_children(1, first_col, 1);
    scene_children(2, second_col, 1);
    scene_children(0, roots, 2);
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(1);
    CHECK_EQ_U64(test, table_row_count(1), 2);
    paint_after_frame(2);
    CHECK_EQ_U64(test, table_row_count(2), 3);
    paint_after_frame(1);
    CHECK_EQ_U64(test, table_row_count(1), 2);
}

static void scene_export_action(uint32_t node) {
    static uint8_t program[192];
    RecordsWriter writer;
    records_program_reset(&scene_program);
    records_program_text(&scene_program, records_op_string, (const uint8_t *)"grid", 4);
    records_program_text(&scene_program, records_op_string, (const uint8_t *)"root", 4);
    records_program_text(&scene_program, records_op_string, (const uint8_t *)"fileName", 8);
    records_program_text(&scene_program, records_op_string, (const uint8_t *)"states", 6);
    records_program_emit(&scene_program, records_op_object, 2, 0);
    records_program_text(&scene_program, records_op_call, (const uint8_t *)"exportCsv", 9);
    records_program_resolve(&scene_program, scene_catalog_slot, RECORDS_NONE);
    uint32_t length = records_program_finish(&scene_program, program, sizeof program);
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = node;
    record->key = table_data_grid_action;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    scene_apply(&writer);
}

static void dropped_filter_exports_same_rows_as_grid(ctest_t *test) {
    static const char expected[] = "v\r\nopen\r\nstopped\r\nclosed\r\n";
    scene_filter_grid(table_data_column_type_enum, "v:contains:op");
    scene_export_action(0);
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 3);
    (void)sdk_action(0, table_data_grid_action);
    JuiSaveChunk chunk = jui_engine_save_take(&engine);
    CHECK_EQ_U64(test, chunk.flags, jui_save_begun | jui_save_ended);
    CHECK_EQ_MEM(test, chunk.bytes.bytes, chunk.bytes.length, expected, (uint32_t)(sizeof expected - 1));
}

static void sort_is_not_filtered_by_operator_table(ctest_t *test) {
    scene_filter_grid(table_data_column_type_enum, "");
    scene_text(0, table_data_grid_sort, "v:desc");
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), 1);
    CHECK_EQ_U64(test, table_data_row(0, 1), 0);
    CHECK_EQ_U64(test, table_data_row(0, 2), 2);
}

static void data_null(const char *path) {
    RecordsWriter writer;
    RecordsDataWrite *record = scene_start(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_null;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    scene_apply(&writer);
}

static void seed_sort_pair(bool as_number) {
    static const char *const value_paths[6] = {"/rows/0/v", "/rows/1/v", "/rows/2/v", "/rows/3/v", "/rows/4/v", "/rows/5/v"};
    static const char *const name_paths[6] = {"/rows/0/n", "/rows/1/n", "/rows/2/n", "/rows/3/n", "/rows/4/n", "/rows/5/n"};
    static const char *const names[6] = {"b", "c", "b", "a", "a", "a"};
    static const int8_t vals[6] = {1, 0, -1, -2, 1, 0};
    data_text("/rows", 0);
    for (uint32_t i = 0; i < 6; i++) {
        data_text(name_paths[i], names[i]);
        if (vals[i] == -1) {
            data_null(value_paths[i]);
        } else if (vals[i] >= 0 && as_number) {
            data_number(value_paths[i], vals[i]);
        } else if (vals[i] >= 0) {
            data_flag(value_paths[i], vals[i] != 0);
        }
    }
}

static void check_rows(ctest_t *test, const uint32_t *expected, uint32_t count) {
    CHECK_EQ_U64(test, table_row_count(0), count);
    for (uint32_t i = 0; i < count; i++) {
        CHECK_EQ_U64(test, table_data_row(0, i), expected[i]);
    }
}

static void boolean_sorts_like_zero_and_one(ctest_t *test) {
    static const uint32_t children[] = {1, 2};
    static const char *const sorts[4] = {"v:asc", "v:desc", "v:asc,n:asc", "v:desc,n:asc"};
    static const uint32_t expected[2][4][6] = {
        {{1, 2, 3, 5, 0, 4}, {0, 4, 1, 2, 3, 5}, {3, 5, 2, 1, 4, 0}, {4, 0, 3, 5, 2, 1}},
        {{1, 5, 0, 4, 2, 3}, {0, 4, 1, 5, 2, 3}, {5, 1, 4, 0, 3, 2}, {4, 0, 5, 1, 3, 2}}};
    static const uint32_t kept[2] = {4, 0};
    for (uint32_t mode = 0; mode < 2; mode++) {
        scene_open();
        seed_sort_pair(mode == 1);
        scene_grid(0, "root", "");
        scene_column(1, "v_col", "v", mode == 1 ? table_data_column_type_number : table_data_column_type_boolean);
        scene_column(2, "n_col", "n", table_data_column_type_text);
        scene_children(0, children, 2);
        for (uint32_t sort_index = 0; sort_index < 4; sort_index++) {
            scene_text(0, table_data_grid_sort, sorts[sort_index]);
            paint_after_frame(0);
            check_rows(test, expected[mode][sort_index], 6);
        }
        scene_text(0, table_data_grid_filter, mode == 1 ? "v:eq:1" : "v:eq:true");
        paint_after_frame(0);
        check_rows(test, kept, 2);
    }
}

CTEST_SUITE("table_filter",
            { "every_type_and_operator_filters_or_leaves_out", every_type_and_operator_filters_or_leaves_out },
            { "dropped_clause_keeps_other_clauses_and_same_field_first", dropped_clause_keeps_other_clauses_and_same_field_first },
            { "all_dropped_clauses_show_every_row_and_select_all", all_dropped_clauses_show_every_row_and_select_all },
            { "missing_type_is_text_and_type_change_refilters", missing_type_is_text_and_type_change_refilters },
            { "duplicate_field_columns_use_first_column_type", duplicate_field_columns_use_first_column_type },
            { "two_grids_same_filter_different_types", two_grids_same_filter_different_types },
            { "dropped_filter_exports_same_rows_as_grid", dropped_filter_exports_same_rows_as_grid },
            { "sort_is_not_filtered_by_operator_table", sort_is_not_filtered_by_operator_table },
            { "boolean_sorts_like_zero_and_one", boolean_sorts_like_zero_and_one })
