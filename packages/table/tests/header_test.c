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
    scene_catalog_slot = 1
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

static void paint_grid(uint32_t node) {
    table_package()->components[table_data_grid].paint(node, sdk_point(0, 0), sdk_size(400, 300));
}

static void paint_grid_width(uint32_t node, uint32_t width) {
    table_package()->components[table_data_grid].paint(node, sdk_point(0, 0), sdk_size(width, 300));
}

static void scene_window(uint32_t width) {
    RecordsWriter writer;
    RecordsViewport *record = scene_start(&writer, records_kind_viewport);
    record->width = width;
    record->height = 300;
    record->scale = jui_scale_unit;
    scene_apply(&writer);
}

static void header_scene(const char *title, double width, double type, double align) {
    scene_single_grid();
    scene_window(400);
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
    scene_window(160);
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

static uint32_t draws_sorted_by(const char *sort) {
    hidden_column_scene();
    scene_property_text(2, table_data_column_field, "other");
    scene_property_text(0, table_data_grid_sort, sort);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    paint_grid_width(0, 160);
    return engine.frame.draw_count;
}

static void hidden_column_draws_nothing(ctest_t *test) {
    uint32_t unsorted = draws_sorted_by("name:none");
    uint32_t sorted_by_hidden = draws_sorted_by("other:asc");
    CHECK_EQ_U64(test, scene_failures, 0);
    CHECK_EQ_U64(test, sorted_by_hidden, unsorted);
    CHECK(test, draw_matching("First title") != 0);
    CHECK(test, draw_matching("Hidden title") == 0);
}

static void triangle_refused_once_at(ctest_t *test, uint32_t remaining) {
    scene_single_grid();
    CHECK_EQ_U64(test, scene_failures, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    engine.frame.point_count = jui_point_cap - remaining;
    uint32_t before_refused = engine.frame.refused;
    uint32_t before_draws = engine.frame.draw_count;
    table_triangle(sdk_point(20, 20), 6, true, 0xff0000ffu);
    CHECK_EQ_U64(test, engine.frame.refused, before_refused + 1);
    CHECK_EQ_U64(test, engine.frame.draw_count, before_draws);
}

static void triangle_stops_when_point_buffer_is_full(ctest_t *test) {
    triangle_refused_once_at(test, 2);
    triangle_refused_once_at(test, 1);
    triangle_refused_once_at(test, 0);
}

static uint32_t focus_ring_count(const JuiDraw **first) {
    uint32_t count = 0;
    *first = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_focus_ring) {
            if (*first == 0) {
                *first = draw;
            }
            count++;
        }
    }
    return count;
}

static void focus_grid(uint8_t keyboard) {
    jui_engine_frame(&engine);
    engine.focus.row = engine.frame.row[0];
    engine.focus.item = engine.frame.item[0];
    engine.focus.keyboard = keyboard;
    jui_engine_frame(&engine);
}

static void empty_grid_scene(bool set_rows) {
    static const uint32_t children[] = {1};
    scene_open();
    if (set_rows) {
        scene_data("/rows", 0);
    }
    scene_window(400);
    scene_grid(0, "root", "");
    scene_column(1, "column");
    scene_children(0, children, 1);
}

static void empty_grid_draws_focus_ring_when_focus_visible(ctest_t *test) {
    const JuiDraw *ring = 0;
    empty_grid_scene(true);
    CHECK_EQ_U64(test, scene_failures, 0);
    focus_grid(jui_focus_pointed);
    CHECK_EQ_U64(test, focus_ring_count(&ring), 0);
    focus_grid(jui_focus_shown);
    CHECK_EQ_U64(test, focus_ring_count(&ring), 1);
    if (ring != 0) {
        CHECK_EQ_U64(test, ring->point, engine.frame.point[0]);
        CHECK_EQ_U64(test, ring->size, engine.frame.size[0]);
    }
    empty_grid_scene(false);
    focus_grid(jui_focus_shown);
    CHECK_EQ_U64(test, focus_ring_count(&ring), 1);
    scene_single_grid();
    scene_window(400);
    scene_property_text(0, table_data_grid_filter, "name:contains:zzz");
    focus_grid(jui_focus_shown);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, table_row_count(0), 0);
    CHECK_EQ_U64(test, focus_ring_count(&ring), 1);
}

static void check_row_ring(ctest_t *test) {
    const JuiDraw *ring = 0;
    CHECK_EQ_U64(test, focus_ring_count(&ring), 1);
    if (ring != 0) {
        jui_frame_enter(&engine);
        CHECK_EQ_U64(test, sdk_top(ring->point), table_row_height());
        CHECK_EQ_U64(test, sdk_height(ring->size), table_row_height());
    }
}

static void grid_with_rows_draws_focus_ring_only_on_cursor_row(ctest_t *test) {
    const JuiDraw *ring = 0;
    scene_single_grid();
    scene_window(400);
    CHECK_EQ_U64(test, scene_failures, 0);
    focus_grid(jui_focus_shown);
    check_row_ring(test);
    scene_data("/rows", 0);
    focus_grid(jui_focus_shown);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, table_row_count(0), 0);
    CHECK_EQ_U64(test, focus_ring_count(&ring), 1);
    if (ring != 0) {
        CHECK_EQ_U64(test, ring->point, engine.frame.point[0]);
        CHECK_EQ_U64(test, ring->size, engine.frame.size[0]);
    }
    scene_rows();
    focus_grid(jui_focus_shown);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, table_row_count(0), scene_count);
    check_row_ring(test);
}

static void head_grid_scene(const uint32_t *widths, const uint32_t *pins, const uint32_t *priorities) {
    static const uint32_t children[] = {1, 2, 3, 4, 5};
    static const char *const names[] = {"c1", "c2", "c3", "c4", "c5"};
    scene_open(); scene_rows(); scene_window(390); scene_grid(0, "root", "");
    for (uint32_t i = 0; i < 5; i++) {
        scene_column(i + 1, names[i]);
        scene_property_number(i + 1, table_data_column_width, widths[i]);
        if (pins != 0 && pins[i] != 0) { scene_property_number(i + 1, table_data_column_pinned, pins[i]); }
        if (priorities != 0 && priorities[i] != 0) { scene_property_number(i + 1, table_data_column_priority, priorities[i]); }
    }
    scene_children(0, children, 5);
}
static uint32_t head_step(uint32_t key) {
    jui_frame_enter(&engine);
    (void)table_grid_event(0, sdk_event_key, key);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    for (uint32_t i = 1; i <= 5; i++) { if (sdk_focused(i) != 0) { return i; } }
    return 0;
}
static void head_keys_pinned_order(ctest_t *test) {
    static const uint32_t widths[] = {100, 140, 140, 140, 100};
    static const uint32_t pins[] = {table_data_column_pinned_end, 0, table_data_column_pinned_start, 0, 0};
    head_grid_scene(widths, pins, 0);
    jui_engine_frame(&engine); jui_frame_enter(&engine); sdk_focus_move(3);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[3]), 0);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[1]), 290);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 2);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 4);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 5);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 1);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[3]), 0);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[1]), 290);
    CHECK_EQ_U64(test, head_step(sdk_key_left), 5);
    CHECK_EQ_U64(test, head_step(sdk_key_left), 4);
    CHECK_EQ_U64(test, head_step(sdk_key_left), 2);
    CHECK_EQ_U64(test, head_step(sdk_key_left), 3);
}
static void head_keys_priority_and_wide(ctest_t *test) {
    static const uint32_t pri_w[] = {120, 120, 120, 120, 120}, pri[] = {0, 0, 2, 3, 4};
    head_grid_scene(pri_w, 0, pri);
    jui_engine_frame(&engine); jui_frame_enter(&engine); sdk_focus_move(2);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 2);
    CHECK_EQ_U64(test, sdk_word(0, 0), 1);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 3);
    static const uint32_t wide_w[] = {100, 450, 100, 100, 100};
    head_grid_scene(wide_w, 0, 0);
    jui_engine_frame(&engine); jui_frame_enter(&engine); sdk_focus_move(1);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 2);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[2]), 0);
    CHECK_EQ_U64(test, head_step(sdk_key_right), 3);
}

static void head_down_moves_focus_to_rows(ctest_t *test) {
    static const uint32_t widths[] = {120, 120, 120, 120, 120}; head_grid_scene(widths, 0, 0);
    jui_engine_frame(&engine); jui_frame_enter(&engine); sdk_focus_move(2);
    CHECK_EQ_U64(test, head_step(sdk_key_down), 0); CHECK(test, sdk_focused(0) != 0 && table_cursor_row(0) == 1);
    sdk_focus_move(2); CHECK_EQ_U64(test, table_grid_event(0, sdk_event_key, sdk_key_up), 0);
    CHECK_EQ_U64(test, head_step(sdk_key_up), 2); CHECK_EQ_U64(test, table_cursor_row(0), 1);
    CHECK_EQ_U64(test, head_step(sdk_key_end), 0); CHECK(test, sdk_focused(0) != 0 && table_cursor_row(0) == scene_count - 1);
    sdk_focus_move(2); CHECK_EQ_U64(test, head_step(sdk_key_home), 0); CHECK(test, sdk_focused(0) != 0 && table_cursor_row(0) == 0);
    empty_grid_scene(true); jui_engine_frame(&engine); jui_frame_enter(&engine); sdk_focus_move(1);
    CHECK(test, table_grid_event(0, sdk_event_key, sdk_key_down) == 1 && sdk_focused(0) != 0 && table_grid_event(0, sdk_event_key, sdk_key_enter) == 0); }
CTEST_SUITE("table_header",
            { "two_word_number_title_stays_on_one_line", two_word_number_title_stays_on_one_line },
            { "narrow_number_title_clips_with_ellipsis", narrow_number_title_clips_with_ellipsis },
            { "narrow_center_title_clips_with_ellipsis", narrow_center_title_clips_with_ellipsis },
            { "hidden_column_draws_nothing", hidden_column_draws_nothing },
            { "triangle_stops_when_point_buffer_is_full", triangle_stops_when_point_buffer_is_full },
            { "empty_grid_draws_focus_ring_when_focus_visible", empty_grid_draws_focus_ring_when_focus_visible },
            { "grid_with_rows_draws_focus_ring_only_on_cursor_row", grid_with_rows_draws_focus_ring_only_on_cursor_row },
            { "head_keys_pinned_order", head_keys_pinned_order },
            { "head_keys_priority_and_wide", head_keys_priority_and_wide },
            { "head_down_moves_focus_to_rows", head_down_moves_focus_to_rows })
