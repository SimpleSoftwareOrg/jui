#include "ctest/ctest.h"
#include "packages/table/table.h"
#include "packages/table/src/parts.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/editing.h"
#include "core/sdk/sdk.h"
#include "records/records.h"

enum {
    scene_bytes = 32768,
    scene_count = 4,
    basic_catalog_slot = 0,
    scene_catalog_slot = 1,
    prefixed_first_frame_reads = 4096,
    prefixed_settled_frame_reads = 600,
    prefixed_measure_reads = 64
};

static const char *const menu_names[scene_count] = {"Latte", "Espresso", "Americano", "Cortado"};
static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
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
    jui_engine_init(&engine);
    scene_catalog(basic_catalog_slot, basic_id, 0);
    scene_catalog(scene_catalog_slot, table_id, table_package()->catalog_hash);
    JuiPackageStatus registered = jui_engine_register(&engine, table_package());
    scene_failures += registered != jui_package_ok ? 1 : 0;
    scene_surface();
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

static void scene_grid(uint32_t slot, const char *name, const char *sort) {
    uint8_t program[64];
    RecordsWriter writer;
    scene_component(slot, scene_catalog_slot, table_data_grid, name);
    records_program_reset(&scene_program);
    records_program_text(&scene_program, records_op_path, (const uint8_t *)"/rows", 5);
    uint32_t length = records_program_finish(&scene_program, program, sizeof program);
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = table_data_grid_rows;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    scene_apply(&writer);
    scene_property_text(slot, table_data_grid_sort, sort);
}

static void scene_property_path(uint32_t slot, uint32_t key, const char *path) {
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

static void scene_rows_named(const char *const *names) {
    static const char *const paths[scene_count] = {"/rows/0/name", "/rows/1/name", "/rows/2/name", "/rows/3/name"};
    scene_data("/rows", 0);
    for (uint32_t i = 0; i < scene_count; i++) {
        scene_data(paths[i], names[i]);
    }
}

static void scene_rows(void) {
    scene_rows_named(menu_names);
}

static void scene_column(uint32_t slot, const char *name) {
    scene_component(slot, scene_catalog_slot, table_data_column, name);
    scene_property_text(slot, table_data_column_field, "name");
    scene_property_text(slot, table_data_column_title, "Name");
}

static void scene_single_grid_named(const char *const *names) {
    static const uint32_t children[] = {1};
    scene_open();
    scene_rows_named(names);
    scene_grid(0, "root", "name:asc");
    scene_column(1, "column");
    scene_children(0, children, 1);
}

static void scene_single_grid(void) {
    scene_single_grid_named(menu_names);
}

static void scene_enum_grid(void) {
    static const uint32_t children[] = {1};
    scene_open();
    scene_data("/rows", 0);
    scene_data("/rows/0/status", "Pending review");
    scene_data("/rows/1/status", "Pending payment");
    scene_grid(0, "root", "status:asc");
    scene_component(1, scene_catalog_slot, table_data_column, "column");
    scene_property_text(1, table_data_column_field, "status");
    scene_property_text(1, table_data_column_title, "Status");
    scene_property_number(1, table_data_column_type, table_data_column_type_enum);
    scene_children(0, children, 1);
}

static uint32_t put_digits(char *out, uint32_t used, uint32_t value) {
    if (value >= 100) {
        out[used++] = (char)('0' + value / 100);
    }
    if (value >= 10) {
        out[used++] = (char)('0' + value / 10 % 10);
    }
    out[used++] = (char)('0' + value % 10);
    return used;
}

static uint32_t put_three(char *out, uint32_t used, uint32_t value) {
    out[used++] = (char)('0' + value / 100);
    out[used++] = (char)('0' + value / 10 % 10);
    out[used++] = (char)('0' + value % 10);
    return used;
}

static void scene_prefixed_grid(void) {
    static const uint32_t children[] = {1};
    static const char prefix[] = "Invoice order ";
    scene_open();
    scene_data("/rows", 0);
    for (uint32_t i = 0; i < table_sort_cap; i++) {
        char path[32];
        char text[32];
        uint32_t value = table_sort_cap - 1 - i;
        memcpy(path, "/rows/", 6);
        uint32_t used = put_digits(path, 6, i);
        memcpy(path + used, "/name", 6);
        memcpy(text, prefix, sizeof prefix - 1);
        uint32_t end = put_three(text, (uint32_t)sizeof prefix - 1, value);
        text[end] = 0;
        scene_data(path, text);
    }
    scene_grid(0, "root", "name:asc");
    scene_column(1, "column");
    scene_property_number(1, table_data_column_width, 160);
    scene_children(0, children, 1);
}

static void paint_grid(uint32_t node);

static uint32_t frame_evals(uint32_t measured) {
    uint32_t before = engine.frame.text_evals;
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)table_package()->components[table_data_grid].measure(0, sdk_size(400, 300));
    if (measured != 0) {
        paint_grid(0);
    }
    return engine.frame.text_evals - before;
}

static void prefixed_rows_build_once_and_read_little(ctest_t *test) {
    scene_prefixed_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    uint32_t builds = table_view_builds();
    uint32_t first_frame = frame_evals(1);
    CHECK_EQ_U64(test, table_row_count(0), table_sort_cap);
    CHECK_EQ_U64(test, table_data_row(0, 0), table_sort_cap - 1);
    CHECK_EQ_U64(test, table_data_row(0, table_sort_cap - 1), 0);
    CHECK_EQ_U64(test, table_view_builds() - builds, 1);
    uint32_t settled_builds = table_view_builds();
    uint32_t total = 0;
    for (uint32_t frame = 0; frame < 3; frame++) {
        total += frame_evals(1);
    }
    CHECK_EQ_U64(test, table_view_builds() - settled_builds, 0);
    uint32_t settled_measure = frame_evals(0);
    CHECK(test, first_frame < prefixed_first_frame_reads);
    CHECK(test, total < prefixed_settled_frame_reads);
    CHECK(test, settled_measure < prefixed_measure_reads);
}

static void scene_two_grids(void) {
    static const uint32_t ascending[] = {3};
    static const uint32_t descending[] = {4};
    static const uint32_t roots[] = {1, 2};
    scene_open();
    scene_rows();
    scene_component(0, basic_catalog_slot, RECORDS_NONE, "root");
    scene_grid(1, "ascending", "name:asc");
    scene_grid(2, "descending", "name:desc");
    scene_column(3, "ascending_column");
    scene_column(4, "descending_column");
    scene_children(1, ascending, 1);
    scene_children(2, descending, 1);
    scene_children(0, roots, 2);
}

static void paint_grid(uint32_t node) {
    table_package()->components[table_data_grid].paint(node, sdk_point(0, 0), sdk_size(400, 300));
}

static void paint_grid_width(uint32_t node, uint32_t width) {
    table_package()->components[table_data_grid].paint(node, sdk_point(0, 0), sdk_size(width, 300));
}

static void header_scene(const char *title, double width, double type, double align) {
    scene_single_grid();
    scene_property_text(1, table_data_column_title, title);
    scene_property_number(1, table_data_column_width, width);
    if (type > 0) {
        scene_property_number(1, table_data_column_type, type);
    }
    if (align > 0) {
        scene_property_number(1, table_data_column_align, align);
    }
}

static void hidden_column_scene(void) {
    static const uint32_t children[] = {1, 2};
    scene_open();
    scene_rows();
    scene_grid(0, "root", "name:asc");
    scene_column(1, "first");
    scene_column(2, "second");
    scene_property_text(1, table_data_column_title, "First title");
    scene_property_text(2, table_data_column_title, "Hidden title");
    scene_property_number(1, table_data_column_width, 140);
    scene_property_number(2, table_data_column_width, 140);
    scene_children(0, children, 2);
}

static bool text_equals(JuiBytes text, const char *expected) {
    uint32_t length = (uint32_t)strlen(expected);
    return text.length == length && memcmp(text.bytes, expected, length) == 0;
}

static const JuiDraw *draw_matching(const char *expected) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && text_equals(jui_engine_draw_text(&engine, draw), expected)) {
            return draw;
        }
    }
    return 0;
}

static const JuiDraw *draw_starting(const char *prefix) {
    uint32_t length = (uint32_t)strlen(prefix);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        JuiBytes text = jui_engine_draw_text(&engine, draw);
        if (draw->kind == jui_draw_text && text.length >= length && memcmp(text.bytes, prefix, length) == 0) {
            return draw;
        }
    }
    return 0;
}

static bool has_ellipsis(JuiBytes text) {
    static const uint8_t mark[3] = {0xE2, 0x80, 0xA6};
    return text.length >= 3 && memcmp(text.bytes + text.length - 3, mark, 3) == 0;
}

static void two_word_number_title_stays_on_one_line(ctest_t *test) {
    header_scene("Two words", 200, table_data_column_type_number, 0);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    paint_grid(0);
    const JuiDraw *draw = draw_matching("Two words");
    CHECK(test, draw != 0);
    if (draw != 0) {
        CHECK(test, sdk_left(draw->point) > 0);
        CHECK_EQ_U64(test, sdk_height(draw->size), sdk_token(sdk_token_line_height_body));
    }
}

static void narrow_number_title_clips_with_ellipsis(ctest_t *test) {
    header_scene("Two long words", 100, table_data_column_type_number, 0);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    paint_grid(0);
    const JuiDraw *draw = draw_starting("Two ");
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t half = sdk_token(sdk_token_icon_size) / (table_halves * table_halves);
    uint32_t mark = padding + half * table_halves;
    CHECK(test, draw != 0);
    if (draw != 0) {
        CHECK(test, has_ellipsis(jui_engine_draw_text(&engine, draw)));
        CHECK(test, sdk_width(draw->size) <= 100 - mark - padding);
        CHECK_EQ_U64(test, sdk_height(draw->size), sdk_token(sdk_token_line_height_body));
    }
}

static void narrow_center_title_clips_with_ellipsis(ctest_t *test) {
    header_scene("Two long words", 100, 0, table_data_column_align_center);
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    paint_grid(0);
    const JuiDraw *draw = draw_starting("Two ");
    CHECK(test, draw != 0);
    if (draw != 0) {
        CHECK(test, has_ellipsis(jui_engine_draw_text(&engine, draw)));
        CHECK_EQ_U64(test, sdk_height(draw->size), sdk_token(sdk_token_line_height_body));
    }
}

static void hidden_column_title_still_draws(ctest_t *test) {
    hidden_column_scene();
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    paint_grid_width(0, 100);
    CHECK(test, draw_matching("Hidden title") != 0);
}

static void paint_after_frame(uint32_t node) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    paint_grid(node);
}

static uint32_t open_single_grid_scene(ctest_t *test) {
    scene_single_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    return table_view_builds();
}

static void one_grid_builds_once_over_three_frames(ctest_t *test) {
    uint32_t before = table_view_builds();
    scene_single_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    for (uint32_t i = 0; i < 3; i++) {
        jui_engine_frame(&engine);
        jui_frame_enter(&engine);
        paint_grid(0);
    }
    CHECK_EQ_U64(test, table_row_count(0), scene_count);
    CHECK_EQ_U64(test, table_data_row(0, 0), 2);
    CHECK_EQ_U64(test, table_data_row(0, scene_count - 1), 0);
    CHECK_EQ_U64(test, table_view_builds() - before, 1);
}

static void two_grids_alternating_build_two_views(ctest_t *test) {
    uint32_t before = table_view_builds();
    scene_two_grids();
    CHECK_EQ_U64(test, scene_failures, 0);
    for (uint32_t i = 0; i < 4; i++) {
        jui_engine_frame(&engine);
        jui_frame_enter(&engine);
        paint_grid(i % 2 == 0 ? 1 : 2);
    }
    CHECK_EQ_U64(test, table_row_count(1), scene_count);
    CHECK_EQ_U64(test, table_data_row(1, 0), 2);
    CHECK_EQ_U64(test, table_row_count(2), scene_count);
    CHECK_EQ_U64(test, table_data_row(2, 0), 0);
    CHECK_EQ_U64(test, table_view_builds() - before, 2);
}

static void changed_sort_rebuilds_once_per_frame(ctest_t *test) {
    uint32_t before = table_view_builds();
    scene_single_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    scene_property_text(0, table_data_grid_sort, "name:desc");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, table_view_builds() - before, 1);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    scene_property_text(0, table_data_grid_sort, "name:asc");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    (void)table_package()->components[table_data_grid].measure(0, sdk_size(400, 300));
    paint_grid(0);
    CHECK_EQ_U64(test, table_view_builds() - before, 2);
    CHECK_EQ_U64(test, table_data_row(0, 0), 2);
}

static void changed_filter_and_cell_rebuild_once_each(ctest_t *test) {
    uint32_t baseline = open_single_grid_scene(test);
    scene_property_text(0, table_data_grid_filter, "name:contains:esp");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    SdkSize measured = table_package()->components[table_data_grid].measure(0, sdk_size(400, 300));
    CHECK(test, sdk_width(measured) > 0);
    paint_grid(0);
    CHECK_EQ_U64(test, table_view_builds() - baseline, 1);
    CHECK_EQ_U64(test, table_row_count(0), 1);
    scene_data("/rows/1/name", "Mocha");
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_view_builds() - baseline, 2);
    CHECK_EQ_U64(test, table_row_count(0), 0);
    scene_property_text(0, table_data_grid_filter, "name:contains:mocha");
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_view_builds() - baseline, 3);
    CHECK_EQ_U64(test, table_row_count(0), 1);
}

static void a_new_start_orders_the_new_rows(ctest_t *test) {
    static const char *const names[scene_count] = {"Ayran", "Water", "Mocha", "Tea"};
    scene_single_grid();
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), 2);
    scene_single_grid_named(names);
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    CHECK_EQ_U64(test, table_data_row(0, scene_count - 1), 1);
}

static void scene_filter_from_a_call(uint32_t node) {
    static uint8_t program[64];
    RecordsWriter writer;
    records_program_reset(&scene_program);
    records_program_emit(&scene_program, records_op_object, 0, 0);
    records_program_text(&scene_program, records_op_call, (const uint8_t *)"fetchFilter", 11);
    records_program_resolve(&scene_program, 0, RECORDS_NONE);
    uint32_t length = records_program_finish(&scene_program, program, sizeof program);
    RecordsProperty *record = scene_start(&writer, records_kind_property);
    record->surface = 0;
    record->component = node;
    record->key = table_data_grid_filter;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    scene_apply(&writer);
}

static void scene_answer(const char *text) {
    static uint8_t value[64];
    RecordsWriter writer;
    records_program_reset(&scene_program);
    records_program_text(&scene_program, records_op_string, (const uint8_t *)text, (uint32_t)strlen(text));
    uint32_t length = records_program_finish(&scene_program, value, sizeof value);
    RecordsFunctionResult *record = scene_start(&writer, records_kind_function_result);
    record->call_id = records_writer_tail(&writer, "r1", 2);
    record->value = records_writer_tail(&writer, value, length);
    record->message = records_writer_tail(&writer, "", 0);
    scene_apply(&writer);
}

static void a_function_result_refilters_the_rows(ctest_t *test) {
    scene_single_grid();
    scene_filter_from_a_call(0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), scene_count);
    scene_answer("name:contains:esp");
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 1);
}

static void a_write_and_its_undo_refilter_the_rows(ctest_t *test) {
    scene_single_grid();
    scene_property_text(0, table_data_grid_filter, "name:contains:esp");
    scene_property_path(1, table_data_column_width, "/rows/1/name");
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 1);
    sdk_write_number(1, table_data_column_width, 5);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 0);
    CHECK(test, jui_frame_undo(&engine, 0));
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 1);
}

static void a_cell_changed_among_many_rows_moves_its_row(ctest_t *test) {
    scene_prefixed_grid();
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), table_sort_cap - 1);
    scene_data("/rows/0/name", "Invoice order");
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    CHECK_EQ_U64(test, table_data_row(0, 1), table_sort_cap - 1);
}

static void enum_sort_breaks_key_ties_with_full_text(ctest_t *test) {
    scene_enum_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_row_count(0), 2);
    CHECK_EQ_U64(test, table_data_row(0, 0), 1);
    CHECK_EQ_U64(test, table_data_row(0, 1), 0);
    scene_property_text(0, table_data_grid_sort, "status:desc");
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_data_row(0, 0), 0);
    CHECK_EQ_U64(test, table_data_row(0, 1), 1);
}

static void emptied_rows_rebuild_an_unsorted_grid(ctest_t *test) {
    scene_single_grid();
    scene_property_text(0, table_data_grid_sort, "missing:asc");
    CHECK_EQ_U64(test, scene_failures, 0);
    paint_after_frame(0);
    uint32_t baseline = table_view_builds();
    CHECK_EQ_U64(test, table_row_count(0), scene_count);
    scene_data("/rows", 0);
    paint_after_frame(0);
    CHECK_EQ_U64(test, table_view_builds() - baseline, 1);
    CHECK_EQ_U64(test, table_row_count(0), 0);
}

CTEST_SUITE("table_view",
            { "one_grid_builds_once_over_three_frames", one_grid_builds_once_over_three_frames },
            { "two_grids_alternating_build_two_views", two_grids_alternating_build_two_views },
            { "prefixed_rows_build_once_and_read_little", prefixed_rows_build_once_and_read_little },
            { "changed_sort_rebuilds_once_per_frame", changed_sort_rebuilds_once_per_frame },
            { "changed_filter_and_cell_rebuild_once_each", changed_filter_and_cell_rebuild_once_each },
            { "a_new_start_orders_the_new_rows", a_new_start_orders_the_new_rows },
            { "a_function_result_refilters_the_rows", a_function_result_refilters_the_rows },
            { "a_write_and_its_undo_refilter_the_rows", a_write_and_its_undo_refilter_the_rows },
            { "a_cell_changed_among_many_rows_moves_its_row", a_cell_changed_among_many_rows_moves_its_row },
            { "enum_sort_breaks_key_ties_with_full_text", enum_sort_breaks_key_ties_with_full_text },
            { "emptied_rows_rebuild_an_unsorted_grid", emptied_rows_rebuild_an_unsorted_grid },
            { "two_word_number_title_stays_on_one_line", two_word_number_title_stays_on_one_line },
            { "narrow_number_title_clips_with_ellipsis", narrow_number_title_clips_with_ellipsis },
            { "narrow_center_title_clips_with_ellipsis", narrow_center_title_clips_with_ellipsis },
            { "hidden_column_title_still_draws", hidden_column_title_still_draws })
