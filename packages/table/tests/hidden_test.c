#include "ctest/ctest.h"
#include "packages/table/src/parts.h"
#include "packages/table/table.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/sdk/sdk.h"
#include "records/records.h"

enum {
    basic_slot = 0,
    table_slot = 1,
    buffer_bytes = 65536,
    phone_width = 360,
    viewport_height = 480,
    double_text = 200,
    normal_text = 100,
    stub_caption_line = 20
};

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
} TestBox;

static const char basic_id[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char table_id[] = "io.github.simplesoftwareorg.jui.table.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static uint32_t sequence = 1;
static RecordsProgramWriter writer_program;

static void apply_record(RecordsWriter *writer, ctest_t *test) {
    uint32_t length = records_writer_finish(writer);
    CHECK_EQ_U64(test, jui_engine_apply(&engine, (JuiBytes){buffer, length}), jui_apply_ok);
}

static void *start_record(RecordsWriter *writer, uint32_t kind) {
    records_writer_open(writer, buffer, buffer_bytes, sequence++);
    return records_writer_start(writer, kind, 0);
}

static void register_catalog(ctest_t *test, uint32_t slot, const char *identifier, uint64_t hash) {
    RecordsWriter writer;
    RecordsCatalog *record = start_record(&writer, records_kind_catalog);
    record->catalog = slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, identifier, (uint32_t)strlen(identifier));
    apply_record(&writer, test);
}

static void set_text_scale(ctest_t *test, uint32_t scale) {
    RecordsWriter writer;
    RecordsPreferences *prefs = start_record(&writer, records_kind_preferences);
    prefs->scheme = records_scheme_light;
    prefs->contrast = 0;
    prefs->motion = records_motion_full;
    prefs->text_scale = scale;
    apply_record(&writer, test);
}

static void open_scene(ctest_t *test, uint32_t width, uint32_t height, uint32_t scale) {
    sequence = 1;
    jui_engine_init(&engine);
    register_catalog(test, basic_slot, basic_id, 0);
    register_catalog(test, table_slot, table_id, table_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, table_package()), jui_package_ok);
    RecordsWriter writer;
    RecordsSurfaceCreate *surface = start_record(&writer, records_kind_surface_create);
    surface->surface = 0;
    surface->catalog = basic_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_record(&writer, test);
    RecordsViewport *viewport = start_record(&writer, records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    apply_record(&writer, test);
    set_text_scale(test, scale);
}

static void add_table_node(ctest_t *test, uint32_t slot, uint32_t type, const char *name) {
    RecordsWriter writer;
    RecordsComponent *record = start_record(&writer, records_kind_component);
    record->surface = 0;
    record->component = slot;
    record->catalog = table_slot;
    record->type = type;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, "", 0);
    apply_record(&writer, test);
}

static void add_basic_node(ctest_t *test, uint32_t slot, const char *name, const char *type_name) {
    RecordsWriter writer;
    RecordsComponent *record = start_record(&writer, records_kind_component);
    record->surface = 0;
    record->component = slot;
    record->catalog = basic_slot;
    record->type = RECORDS_NONE;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    apply_record(&writer, test);
}

static void add_children(ctest_t *test, uint32_t parent, const uint32_t *children, uint32_t count) {
    RecordsWriter writer;
    RecordsChildren *record = start_record(&writer, records_kind_children);
    record->surface = 0;
    record->component = parent;
    record->key = RECORDS_NONE;
    record->template = RECORDS_NONE;
    record->count = count;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->list = records_writer_tail(&writer, children, count * (uint32_t)sizeof children[0]);
    apply_record(&writer, test);
}

static void set_text(ctest_t *test, uint32_t slot, uint32_t key, const char *text) {
    RecordsWriter writer;
    RecordsProperty *record = start_record(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply_record(&writer, test);
}

static void set_number(ctest_t *test, uint32_t slot, uint32_t key, double number) {
    RecordsWriter writer;
    RecordsProperty *record = start_record(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_number;
    record->number = number;
    apply_record(&writer, test);
}

static void set_path(ctest_t *test, uint32_t slot, uint32_t key, const char *path) {
    uint8_t program[64];
    RecordsWriter writer;
    records_program_reset(&writer_program);
    records_program_text(&writer_program, records_op_path, (const uint8_t *)path, (uint32_t)strlen(path));
    uint32_t length = records_program_finish(&writer_program, program, sizeof program);
    RecordsProperty *record = start_record(&writer, records_kind_property);
    record->surface = 0;
    record->component = slot;
    record->key = key;
    record->value = records_value_program;
    record->text = records_writer_tail(&writer, program, length);
    apply_record(&writer, test);
}

static void write_array(ctest_t *test, const char *path, double count) {
    RecordsWriter writer;
    RecordsDataWrite *record = start_record(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_array;
    record->number = count;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    apply_record(&writer, test);
}

static void write_string(ctest_t *test, const char *path, const char *text) {
    RecordsWriter writer;
    RecordsDataWrite *record = start_record(&writer, records_kind_data_write);
    record->surface = 0;
    record->value = records_value_string;
    record->path = records_writer_tail(&writer, path, (uint32_t)strlen(path));
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply_record(&writer, test);
}

static uint32_t put_uint(char *out, uint32_t used, uint32_t value) {
    char digits[12];
    uint32_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0);
    while (count > 0) {
        out[used++] = digits[--count];
    }
    return used;
}

typedef struct {
    uint32_t grid;
    uint32_t column;
    uint32_t mode;
    uint32_t width;
} GridSpec;

static void write_row(ctest_t *test, uint32_t index, const char *key, const char *name) {
    char path[32];
    memcpy(path, "/rows/", 6);
    uint32_t length = put_uint(path, 6, index);
    memcpy(path + length, "/id", 4);
    write_string(test, path, key);
    memcpy(path + length, "/name", 6);
    write_string(test, path, name);
}

static void paint(ctest_t *test) {
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static uint32_t node_of(ctest_t *test, uint32_t component_slot) {
    for (uint32_t index = 0; index < engine.frame.nodes; index++) {
        if (engine.frame.row[index] == component_slot) {
            return index;
        }
    }
    CHECK(test, false);
    return 0;
}

static TestBox box_of_draw(const JuiDraw *draw) {
    return (TestBox){sdk_left(draw->point), sdk_top(draw->point), sdk_width(draw->size), sdk_height(draw->size)};
}

static bool boxes_overlap(TestBox first, TestBox second) {
    return first.left < second.left + second.width && second.left < first.left + first.width &&
           first.top < second.top + second.height && second.top < first.top + first.height;
}

static bool text_is(const JuiDraw *draw, const char *expected) {
    uint32_t length = (uint32_t)strlen(expected);
    JuiBytes words = jui_frame_words(&engine.frame, draw);
    return draw->kind == jui_draw_text && words.length == length &&
           memcmp(words.bytes, expected, length) == 0;
}

static const JuiDraw *find_text(uint32_t node, const char *expected) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->node == node && text_is(draw, expected)) {
            return draw;
        }
    }
    return 0;
}

static const JuiDescription *description_of(uint32_t node) {
    const JuiDescription *found = 0;
    for (uint32_t index = 0; index < engine.frame.description_count; index++) {
        if (engine.frame.descriptions[index].node == node) {
            found = &engine.frame.descriptions[index];
        }
    }
    return found;
}

static void check_description(ctest_t *test, uint32_t node, const char *expected) {
    const JuiDescription *found = description_of(node);
    if (expected == 0) {
        CHECK(test, found == 0);
        return;
    }
    CHECK(test, found != 0);
    if (found != 0) {
        CHECK_EQ_MEM(test, engine.frame.text + found->offset, found->length, expected, (uint32_t)strlen(expected));
    }
}

static void check_inside(ctest_t *test, uint32_t node, TestBox box) {
    uint32_t left = sdk_left(engine.frame.point[node]);
    uint32_t top = sdk_top(engine.frame.point[node]);
    uint32_t width = sdk_width(engine.frame.size[node]);
    uint32_t height = sdk_height(engine.frame.size[node]);
    CHECK(test, box.left >= left);
    CHECK(test, box.top >= top);
    CHECK(test, box.left + box.width <= left + width);
    CHECK(test, box.top + box.height <= top + height);
}

static void check_bar_clear(ctest_t *test, TestBox note_box, const JuiScroll *scroll) {
    TestBox bar = {sdk_left(scroll->rect.point), sdk_top(scroll->rect.point),
                   sdk_width(scroll->rect.size), sdk_height(scroll->rect.size)};
    if (scroll->axis == sdk_axis_horizontal) {
        uint32_t room = sdk_scroll_room();
        uint32_t bar_top = bar.top + bar.height > room ? bar.top + bar.height - room : bar.top;
        CHECK(test, note_box.top + note_box.height <= bar_top);
        return;
    }
    CHECK(test, note_box.top >= bar.top + bar.height);
}

static void check_note_clear(ctest_t *test, uint32_t node, const JuiDraw *note) {
    TestBox note_box = box_of_draw(note);
    check_inside(test, node, note_box);
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->node == node && draw != note && draw->kind == jui_draw_text) {
            CHECK(test, !boxes_overlap(note_box, box_of_draw(draw)));
        }
    }
    for (uint32_t index = 0; index < engine.frame.scroll_count; index++) {
        if (engine.frame.scrolls[index].node == node) {
            check_bar_clear(test, note_box, &engine.frame.scrolls[index]);
        }
    }
}

static void setup_grid(ctest_t *test, GridSpec spec) {
    uint32_t kids[] = {spec.column};
    add_table_node(test, spec.grid, table_data_grid, spec.grid == 0 ? "root" : "grid");
    set_path(test, spec.grid, table_data_grid_rows, "/rows");
    set_text(test, spec.grid, table_data_grid_row_key, "id");
    set_path(test, spec.grid, table_data_grid_filter, "/filter");
    set_path(test, spec.grid, table_data_grid_selection, "/selection");
    set_number(test, spec.grid, table_data_grid_selection_mode, spec.mode);
    add_table_node(test, spec.column, table_data_column, "col");
    set_text(test, spec.column, table_data_column_field, "name");
    set_text(test, spec.column, table_data_column_title, "Name");
    if (spec.width > 0) {
        set_number(test, spec.column, table_data_column_width, (double)spec.width);
    }
    add_children(test, spec.grid, kids, 1);
}

static void check_empty_word(ctest_t *test, const char *expected) {
    paint(test);
    CHECK(test, find_text(node_of(test, 0), expected) != 0);
    check_description(test, node_of(test, 0), expected);
}

static void seed_two_rows(ctest_t *test, uint32_t count) {
    write_array(test, "/rows", count);
    write_row(test, 0, "1", "Ana");
    write_row(test, 1, "2", "Boris");
    write_array(test, "/selection", 0);
    write_string(test, "/selection/0", "2");
    write_string(test, "/filter", "name:contains:an");
}

static void hidden_note_drawn_below_rows_and_clears(ctest_t *test) {
    open_scene(test, phone_width, viewport_height, normal_text);
    seed_two_rows(test, 0);
    setup_grid(test, (GridSpec){0, 1, table_data_grid_selection_mode_single, 0});
    paint(test);
    uint32_t node = node_of(test, 0);
    const JuiDraw *row = find_text(node, "Ana");
    const JuiDraw *note = find_text(node, "Hidden by the filter: 1 chosen");
    CHECK(test, row != 0);
    CHECK(test, note != 0);
    if (row != 0 && note != 0) {
        CHECK(test, sdk_top(note->point) >= sdk_top(row->point) + sdk_height(row->size));
        check_note_clear(test, node, note);
    }
    check_description(test, node, "Hidden by the filter: 1 chosen");

    write_string(test, "/filter", "");
    paint(test);
    CHECK(test, find_text(node_of(test, 0), "Hidden by the filter: 1 chosen") == 0);
    check_description(test, node_of(test, 0), 0);
}

static void empty_and_hidden_both_drawn_and_heard(ctest_t *test) {
    open_scene(test, phone_width, viewport_height, normal_text);
    write_array(test, "/rows", 0);
    write_row(test, 0, "1", "Ana");
    write_array(test, "/selection", 0);
    write_string(test, "/selection/0", "1");
    write_string(test, "/filter", "name:contains:zzz");
    setup_grid(test, (GridSpec){0, 1, table_data_grid_selection_mode_single, 0});
    set_text(test, 0, table_data_grid_empty_text, "Nothing yet");
    paint(test);
    uint32_t node = node_of(test, 0);
    const JuiDraw *empty = find_text(node, "No rows for this filter");
    const JuiDraw *note = find_text(node, "Hidden by the filter: 1 chosen");
    CHECK(test, empty != 0);
    CHECK(test, note != 0);
    if (empty != 0 && note != 0) {
        check_note_clear(test, node, note);
        CHECK(test, sdk_top(note->point) >= sdk_top(empty->point) + sdk_height(empty->size));
    }
    check_description(test, node, "No rows for this filter, Hidden by the filter: 1 chosen");
}

static void empty_words_for_all_states(ctest_t *test) {
    open_scene(test, phone_width, viewport_height, normal_text);
    write_array(test, "/rows", 0);
    write_array(test, "/selection", 0);
    write_string(test, "/filter", "");
    setup_grid(test, (GridSpec){0, 1, table_data_grid_selection_mode_single, 0});
    check_empty_word(test, "No rows");

    write_string(test, "/filter", "name:contains:zzz");
    check_empty_word(test, "No rows for this filter");

    set_text(test, 0, table_data_grid_empty_text, "Nothing yet");
    check_empty_word(test, "Nothing yet");

    write_row(test, 0, "1", "Ana");
    check_empty_word(test, "No rows for this filter");

    write_string(test, "/filter", "missing:contains:zzz");
    paint(test);
    CHECK(test, find_text(node_of(test, 0), "Ana") != 0);
    CHECK(test, find_text(node_of(test, 0), "No rows for this filter") == 0);

    set_text(test, 0, table_data_grid_empty_text, "");
    write_array(test, "/rows", 0);
    check_empty_word(test, "No rows");
    CHECK(test, find_text(node_of(test, 0), "No rows for this filter") == 0);
}

static void check_row_weighted_wrap(ctest_t *test, uint32_t scale) {
    uint32_t kids[] = {1, 2};
    open_scene(test, phone_width, viewport_height, scale);
    write_array(test, "/rows", 0);
    write_row(test, 0, "1", "Ana");
    write_row(test, 1, "2", "Boris");
    write_row(test, 2, "3", "Cara");
    write_row(test, 3, "4", "Dana");
    write_array(test, "/selection", 0);
    write_string(test, "/selection/0", "2");
    write_string(test, "/filter", "name:contains:a");
    add_basic_node(test, 0, "root", "Row");
    setup_grid(test, (GridSpec){1, 3, table_data_grid_selection_mode_multiple, 260});
    set_number(test, 1, sdk_slot_weight, 1);
    setup_grid(test, (GridSpec){2, 4, table_data_grid_selection_mode_single, 260});
    set_number(test, 2, sdk_slot_weight, 1);
    add_children(test, 0, kids, 2);
    paint(test);
    uint32_t node = node_of(test, 1);
    const JuiDraw *note = find_text(node, "Hidden by the filter: 1 chosen");
    CHECK(test, note != 0);
    if (note != 0) {
        CHECK(test, sdk_width(engine.frame.size[node]) <= phone_width / 2);
        CHECK(test, sdk_height(note->size) > stub_caption_line);
        check_note_clear(test, node, note);
    }
    set_text_scale(test, normal_text);
}

static void row_weighted_wraps_at_100_and_200(ctest_t *test) {
    check_row_weighted_wrap(test, normal_text);
    check_row_weighted_wrap(test, double_text);
}

static void windowed_grid_with_holes_says_nothing(ctest_t *test) {
    open_scene(test, phone_width, viewport_height, normal_text);
    seed_two_rows(test, 10);
    setup_grid(test, (GridSpec){0, 1, table_data_grid_selection_mode_single, 0});
    paint(test);
    CHECK(test, find_text(node_of(test, 0), "Hidden by the filter: 1 chosen") == 0);
    check_description(test, node_of(test, 0), 0);
}

static void note_wraps_at_360_and_200_percent(ctest_t *test) {
    open_scene(test, phone_width, viewport_height, double_text);
    seed_two_rows(test, 0);
    setup_grid(test, (GridSpec){0, 1, table_data_grid_selection_mode_single, 420});
    paint(test);
    uint32_t node = node_of(test, 0);
    const JuiDraw *note = find_text(node, "Hidden by the filter: 1 chosen");
    CHECK(test, note != 0);
    if (note != 0) {
        CHECK(test, sdk_height(note->size) >= stub_caption_line);
        check_note_clear(test, node, note);
    }
    set_text_scale(test, normal_text);
}

static void shown_and_hidden_ticked_counts_only_hidden(ctest_t *test) {
    open_scene(test, phone_width, viewport_height, normal_text);
    seed_two_rows(test, 0);
    write_string(test, "/selection/1", "1");
    setup_grid(test, (GridSpec){0, 1, table_data_grid_selection_mode_multiple, 0});
    paint(test);
    uint32_t node = node_of(test, 0);
    const JuiDraw *note = find_text(node, "Hidden by the filter: 1 chosen");
    CHECK(test, find_text(node, "Ana") != 0);
    CHECK(test, note != 0);
    if (note != 0) {
        check_note_clear(test, node, note);
    }
    check_description(test, node, "Hidden by the filter: 1 chosen");
}

CTEST_SUITE("table_hidden",
            { "hidden_note_drawn_below_rows_and_clears", hidden_note_drawn_below_rows_and_clears },
            { "empty_and_hidden_both_drawn_and_heard", empty_and_hidden_both_drawn_and_heard },
            { "empty_words_for_all_states", empty_words_for_all_states },
            { "row_weighted_wraps_at_100_and_200", row_weighted_wraps_at_100_and_200 },
            { "windowed_grid_with_holes_says_nothing", windowed_grid_with_holes_says_nothing },
            { "note_wraps_at_360_and_200_percent", note_wraps_at_360_and_200_percent },
            { "shown_and_hidden_ticked_counts_only_hidden", shown_and_hidden_ticked_counts_only_hidden })
