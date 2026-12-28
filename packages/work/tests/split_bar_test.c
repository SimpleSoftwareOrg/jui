#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "records/records.h"
#include "theme/theme_axes.h"

enum {
    basic_catalog = 0,
    work_catalog = 1,
    root_slot = 0,
    bar_slot = 1,
    part_base = 2,
    record_bytes = 1024,
    default_view_width = 400,
    default_view_height = 200,
    health_width = 300,
    framed_width = 400,
    min_width = 48,
    too_narrow = 20,
    min_height = 20,
    max_parts = 9
};

static const char work_catalog_name[] = "io.github.simplesoftwareorg.jui.work.v1";
static const char basic_catalog_name[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char *const part_names[max_parts] = {"p1", "p2", "p3", "p4", "p5", "p6", "p7", "p8", "p9"};
static JuiEngine engine;
static _Alignas(8) uint8_t record_buffer[record_bytes];
static uint8_t program_buffer[record_bytes];
static RecordsWriter writer;
static RecordsProgramWriter program_writer;
static uint32_t sequence;

static uint32_t text_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length += 1;
    }
    return length;
}

static void *begin_record(uint32_t kind) {
    sequence += 1;
    records_writer_open(&writer, record_buffer, record_bytes, sequence);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan tail_text(const char *text) {
    return records_writer_tail(&writer, text, text_length(text));
}

static void finish_record(void) {
    JuiBytes bytes = {record_buffer, records_writer_finish(&writer)};
    (void)jui_engine_apply(&engine, bytes);
}

static void add_catalog(uint32_t slot, const char *name, uint64_t hash) {
    RecordsCatalog *catalog = begin_record(records_kind_catalog);
    catalog->catalog = slot;
    catalog->catalog_hash = hash;
    catalog->catalog_id = tail_text(name);
    finish_record();
}

static void add_component(uint32_t slot, uint32_t kind, const char *name, const char *type) {
    RecordsComponent *component = begin_record(records_kind_component);
    component->component = slot;
    component->catalog = type != 0 ? basic_catalog : work_catalog;
    component->type = kind;
    component->component_id = tail_text(name);
    if (type != 0) {
        component->type_name = tail_text(type);
    }
    finish_record();
}

static void add_children(uint32_t parent, const uint32_t *children, uint32_t count) {
    RecordsChildren *list = begin_record(records_kind_children);
    list->component = parent;
    list->key = RECORDS_NONE;
    list->template = RECORDS_NONE;
    list->count = count;
    list->key_name = tail_text("children");
    list->list = records_writer_tail(&writer, children, count * sizeof(uint32_t));
    finish_record();
}

static void open_engine(uint32_t width) {
    jui_engine_init(&engine);
    sequence = 0;
    add_catalog(basic_catalog, basic_catalog_name, 0);
    add_catalog(work_catalog, work_catalog_name, work_package()->catalog_hash);
    (void)jui_engine_register(&engine, work_package());
    RecordsSurfaceCreate *surface = begin_record(records_kind_surface_create);
    surface->catalog = basic_catalog;
    surface->surface_id = tail_text("main");
    finish_record();
    RecordsViewport *viewport = begin_record(records_kind_viewport);
    viewport->width = width;
    viewport->height = default_view_height;
    viewport->scale = jui_scale_unit;
    finish_record();
}

static void open_bar(uint32_t width, uint32_t count) {
    open_engine(width);
    uint32_t parts[max_parts] = {0};
    uint32_t root_children[] = {bar_slot};
    add_component(root_slot, RECORDS_NONE, "root", "Column");
    add_component(bar_slot, work_split_bar, "bar", 0);
    for (uint32_t i = 0; i < count; i++) {
        parts[i] = part_base + i;
        add_component(parts[i], work_split_part, part_names[i], 0);
    }
    add_children(root_slot, root_children, 1);
    add_children(bar_slot, parts, count);
}

static void open_outside(void) {
    open_engine(default_view_width);
    uint32_t root_children[] = {part_base};
    add_component(root_slot, RECORDS_NONE, "root", "Column");
    add_component(part_base, work_split_part, "p1", 0);
    add_children(root_slot, root_children, 1);
}

static void set_text(uint32_t component, uint32_t slot, const char *text) {
    RecordsProperty *prop = begin_record(records_kind_property);
    prop->component = component;
    prop->key = slot;
    prop->value = records_value_string;
    prop->text = tail_text(text);
    finish_record();
}

static void set_number(uint32_t component, uint32_t slot, double number) {
    RecordsProperty *prop = begin_record(records_kind_property);
    prop->component = component;
    prop->key = slot;
    prop->value = records_value_number;
    prop->number = number;
    finish_record();
}

static void set_flag(uint32_t component, uint32_t slot, bool flag) {
    RecordsProperty *prop = begin_record(records_kind_property);
    prop->component = component;
    prop->key = slot;
    prop->value = records_value_boolean;
    prop->number = flag ? 1 : 0;
    finish_record();
}

static void bind_path(uint32_t component, uint32_t slot, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, text_length(path));
    uint32_t length = records_program_finish(&program_writer, program_buffer, record_bytes);
    RecordsProperty *prop = begin_record(records_kind_property);
    prop->component = component;
    prop->key = slot;
    prop->value = records_value_program;
    prop->text = records_writer_tail(&writer, program_buffer, length);
    finish_record();
}

static void set_data_null(const char *path) {
    RecordsDataWrite *write = begin_record(records_kind_data_write);
    write->value = records_value_null;
    write->path = tail_text(path);
    finish_record();
}

static uint32_t node_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            return node;
        }
    }
    return 0;
}

static const JuiA11y *a11y_of(uint32_t slot) {
    uint32_t row = jui_component_row(&engine.tables, slot);
    for (uint32_t index = 0; index < engine.frame.a11y_count; index++) {
        if (engine.frame.row[engine.frame.a11y[index].node] == row) {
            return &engine.frame.a11y[index];
        }
    }
    return 0;
}

static bool a11y_text_is(uint32_t offset, uint32_t length, const char *expected) {
    uint32_t wanted = text_length(expected);
    if (length != wanted) {
        return false;
    }
    JuiBytes bytes = jui_frame_text(&engine.frame, offset, length);
    return bytes.length == wanted && memcmp(bytes.bytes, expected, wanted) == 0;
}

static bool name_is(uint32_t slot, const char *expected) {
    const JuiA11y *entry = a11y_of(slot);
    if (entry == 0) {
        return false;
    }
    JuiBytes bytes = jui_frame_name(&engine, entry->node, entry->text_offset, entry->text_length);
    uint32_t wanted = text_length(expected);
    return bytes.length == wanted && memcmp(bytes.bytes, expected, wanted) == 0;
}

static bool value_is(uint32_t slot, const char *expected) {
    const JuiA11y *entry = a11y_of(slot);
    return entry != 0 && a11y_text_is(entry->value_offset, entry->value_length, expected);
}

static uint32_t role_count(uint32_t role) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < engine.frame.a11y_count; index++) {
        count += engine.frame.a11y[index].role == role;
    }
    return count;
}

static uint32_t draw_count_of(uint32_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        count += engine.frame.draws[index].kind == kind;
    }
    return count;
}

static const JuiDraw *nth_draw(uint32_t kind, uint32_t index) {
    for (uint32_t place = 0; place < engine.frame.draw_count; place++) {
        if (engine.frame.draws[place].kind == kind) {
            if (index == 0) {
                return &engine.frame.draws[place];
            }
            index -= 1;
        }
    }
    return 0;
}

static void draw_bounds(const JuiDraw *draw, uint32_t *bounds) {
    bounds[0] = UINT32_MAX;
    bounds[1] = UINT32_MAX;
    bounds[2] = 0;
    bounds[3] = 0;
    for (uint32_t index = 0; index < draw->text_length; index++) {
        SdkPoint point = engine.frame.points[draw->text_offset + index];
        uint32_t left = sdk_left(point);
        uint32_t top = sdk_top(point);
        bounds[0] = left < bounds[0] ? left : bounds[0];
        bounds[1] = top < bounds[1] ? top : bounds[1];
        bounds[2] = left > bounds[2] ? left : bounds[2];
        bounds[3] = top > bounds[3] ? top : bounds[3];
    }
}

static void heights_follow_the_token(ctest_t *test) {
    for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
        CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density));
        open_bar(default_view_width, 1);
        set_text(bar_slot, work_split_bar_label, "Spending");
        set_number(part_base, work_split_part_length, 1000);
        jui_engine_frame(&engine);
        uint32_t token = sdk_token(sdk_token_control_height);
        uint32_t expected = token / 2 > min_height ? token / 2 : min_height;
        CHECK_EQ_U64(test, sdk_height(engine.frame.size[node_of(bar_slot)]), expected);
    }
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void round_ends_sit_on_the_first_and_last_piece(ctest_t *test) {
    open_bar(health_width, 3);
    set_text(bar_slot, work_split_bar_label, "Spending");
    set_number(part_base, work_split_part_length, 579);
    set_number(part_base + 1, work_split_part_length, 254);
    set_number(part_base + 2, work_split_part_length, 167);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 5);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_stroke), 0);
    CHECK_EQ_U64(test, nth_draw(jui_draw_fill, 0)->text_length, 14);
    CHECK_EQ_U64(test, nth_draw(jui_draw_fill, 1)->text_length, 2);
    CHECK_EQ_U64(test, nth_draw(jui_draw_fill, 2)->text_length, 2);
    CHECK_EQ_U64(test, nth_draw(jui_draw_fill, 3)->text_length, 14);
    CHECK_EQ_U64(test, nth_draw(jui_draw_fill, 4)->text_length, 2);
    uint32_t left = sdk_left(engine.frame.point[node_of(bar_slot)]);
    uint32_t top = sdk_top(engine.frame.point[node_of(bar_slot)]);
    uint32_t bar_h = sdk_height(engine.frame.size[node_of(bar_slot)]);
    uint32_t bounds[4];
    draw_bounds(nth_draw(jui_draw_fill, 0), bounds);
    CHECK_EQ_U64(test, bounds[0], left * sdk_path_unit);
    CHECK_EQ_U64(test, bounds[2], (left + 170) * sdk_path_unit);
    CHECK_EQ_U64(test, bounds[1], top * sdk_path_unit);
    CHECK_EQ_U64(test, bounds[3], (top + bar_h) * sdk_path_unit);
    draw_bounds(nth_draw(jui_draw_fill, 2), bounds);
    CHECK_EQ_U64(test, bounds[0], (left + 173) * sdk_path_unit);
    CHECK_EQ_U64(test, bounds[2], (left + 247) * sdk_path_unit);
    draw_bounds(nth_draw(jui_draw_fill, 3), bounds);
    CHECK_EQ_U64(test, bounds[0], (left + 250) * sdk_path_unit);
    CHECK_EQ_U64(test, bounds[2], (left + 300) * sdk_path_unit);
}

static void single_piece_has_two_round_ends(ctest_t *test) {
    open_bar(health_width, 1);
    set_text(bar_slot, work_split_bar_label, "Spending");
    set_number(part_base, work_split_part_length, 1000);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 1);
    CHECK_EQ_U64(test, nth_draw(jui_draw_fill, 0)->text_length, 14);
}

static void check_framed_line(ctest_t *test) {
    uint32_t border = sdk_token(sdk_token_border_width);
    border = border < 1 ? 1 : border;
    const JuiDraw *line = nth_draw(jui_draw_stroke, 0);
    CHECK(test, line != 0);
    if (line == 0) {
        return;
    }
    CHECK_EQ_U64(test, line->size & sdk_pen_width_mask, border * 2 * sdk_path_unit);
    CHECK(test, (line->size & sdk_pen_closed) != 0);
    CHECK_EQ_U64(test, line->style, sdk_token(sdk_token_color_error));
    CHECK_EQ_U64(test, line->text_length, 4);
    uint32_t bounds[4];
    draw_bounds(line, bounds);
    uint32_t left = sdk_left(engine.frame.point[node_of(bar_slot)]);
    uint32_t top = sdk_top(engine.frame.point[node_of(bar_slot)]);
    uint32_t height = sdk_height(engine.frame.size[node_of(bar_slot)]);
    CHECK(test, bounds[0] >= left * sdk_path_unit && bounds[2] <= (left + framed_width) * sdk_path_unit);
    CHECK(test, bounds[1] >= top * sdk_path_unit && bounds[3] <= (top + height) * sdk_path_unit);
}

static void framed_is_only_a_line_in_the_tone(ctest_t *test) {
    open_bar(framed_width, 3);
    set_text(bar_slot, work_split_bar_label, "Spending");
    set_number(part_base, work_split_part_length, 333);
    set_number(part_base + 1, work_split_part_length, 334);
    set_number(part_base + 2, work_split_part_length, 333);
    set_flag(part_base + 1, work_split_part_framed, true);
    set_text(part_base + 1, work_split_part_tone, "error");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 4); CHECK_EQ_U64(test, draw_count_of(jui_draw_stroke), 1);
    check_framed_line(test);
}

static uint64_t run_unknown_case(bool bind_null, bool has_zero) {
    open_bar(default_view_width, 1);
    set_text(bar_slot, work_split_bar_label, "Spending");
    set_text(part_base, work_split_part_text, "Food, unknown");
    if (bind_null) {
        bind_path(part_base, work_split_part_length, "/amount");
        set_data_null("/amount");
    } else if (has_zero) {
        set_number(part_base, work_split_part_length, 0);
    }
    jui_engine_frame(&engine);
    return engine.frame.digest;
}

static void unknown_is_not_zero(ctest_t *test) {
    uint64_t missing = run_unknown_case(false, false);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 1);
    CHECK(test, a11y_of(bar_slot) != 0 && a11y_of(bar_slot)->role == sdk_role_group);
    CHECK(test, name_is(bar_slot, "Spending"));
    CHECK(test, value_is(bar_slot, "unknown"));
    CHECK(test, name_is(part_base, "Food, unknown"));
    uint64_t null = run_unknown_case(true, false);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 1);
    CHECK(test, value_is(bar_slot, "unknown"));
    uint64_t zero = run_unknown_case(false, true);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 0);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_stroke), 0);
    CHECK(test, value_is(bar_slot, ""));
    CHECK(test, missing != zero && null != zero);
}

static void known_zeroes_are_not_unknown(ctest_t *test) {
    open_bar(default_view_width, 2);
    set_text(bar_slot, work_split_bar_label, "Spending");
    set_text(part_base, work_split_part_text, "Rent, 0");
    set_text(part_base + 1, work_split_part_text, "Food, 0");
    set_number(part_base, work_split_part_length, 0);
    set_number(part_base + 1, work_split_part_length, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 0);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_stroke), 0);
    CHECK(test, value_is(bar_slot, ""));
    CHECK(test, name_is(part_base, "Rent, 0")); CHECK(test, name_is(part_base + 1, "Food, 0"));
}

static void nine_children_leave_the_last_out(ctest_t *test) {
    open_bar(default_view_width, max_parts);
    set_text(bar_slot, work_split_bar_label, "Spending");
    for (uint32_t i = 0; i < max_parts; i++) {
        set_text(part_base + i, work_split_part_text, part_names[i]);
        set_number(part_base + i, work_split_part_length, 125);
    }
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 10);
    CHECK_EQ_U64(test, role_count(sdk_role_image), 8);
    CHECK(test, a11y_of(part_base + 7) != 0); CHECK(test, a11y_of(part_base + 8) == 0);
    CHECK(test, jui_component_noted(&engine.tables, jui_component_row(&engine.tables, bar_slot), jui_note_unshown_told));
}

static void check_spoken_places(ctest_t *test) {
    SdkPoint bar_at = engine.frame.point[node_of(bar_slot)];
    SdkSize bar_size = engine.frame.size[node_of(bar_slot)];
    SdkPoint food_at = engine.frame.point[node_of(part_base)];
    SdkSize food_size = engine.frame.size[node_of(part_base)];
    SdkPoint zero_at = engine.frame.point[node_of(part_base + 1)];
    SdkSize zero_size = engine.frame.size[node_of(part_base + 1)];
    SdkPoint rent_at = engine.frame.point[node_of(part_base + 2)];
    SdkSize rent_size = engine.frame.size[node_of(part_base + 2)];
    CHECK_EQ_U64(test, sdk_left(food_at) - sdk_left(bar_at), 0);
    CHECK_EQ_U64(test, sdk_width(food_size), 148);
    CHECK_EQ_U64(test, sdk_left(zero_at), sdk_left(bar_at));
    CHECK_EQ_U64(test, sdk_width(zero_size), health_width);
    CHECK_EQ_U64(test, sdk_height(zero_size), sdk_height(bar_size));
    CHECK_EQ_U64(test, sdk_left(rent_at) - sdk_left(bar_at), 151);
    CHECK_EQ_U64(test, sdk_width(rent_size), 149);
}

static void spoken_tree_places_drawn_and_undrawn_parts(ctest_t *test) {
    open_bar(health_width, 3);
    set_text(bar_slot, work_split_bar_label, "Spending");
    set_text(part_base, work_split_part_text, "Food, 500");
    set_text(part_base + 1, work_split_part_text, "Zero, 0");
    set_text(part_base + 2, work_split_part_text, "Rent, 500");
    set_number(part_base, work_split_part_length, 500);
    set_number(part_base + 1, work_split_part_length, 0);
    set_number(part_base + 2, work_split_part_length, 500);
    jui_engine_frame(&engine);
    CHECK(test, a11y_of(bar_slot) != 0 && a11y_of(bar_slot)->role == sdk_role_group);
    CHECK_EQ_U64(test, role_count(sdk_role_image), 3);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_text), 0);
    CHECK_EQ_U64(test, engine.frame.target_count, 0);
    CHECK(test, name_is(bar_slot, "Spending") && value_is(bar_slot, ""));
    CHECK(test, name_is(part_base, "Food, 500"));
    CHECK(test, name_is(part_base + 1, "Zero, 0"));
    CHECK(test, name_is(part_base + 2, "Rent, 500"));
    check_spoken_places(test);
}

static void part_outside_a_bar_is_silent(ctest_t *test) {
    open_outside();
    set_text(part_base, work_split_part_text, "Outside");
    set_number(part_base, work_split_part_length, 1000);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_fill), 0);
    CHECK_EQ_U64(test, draw_count_of(jui_draw_stroke), 0); CHECK_EQ_U64(test, draw_count_of(jui_draw_text), 0);
    CHECK_EQ_U64(test, role_count(sdk_role_image), 0);
    CHECK(test, a11y_of(part_base) == 0);
}

static void start_leaves_a_gap(ctest_t *test) {
    open_bar(default_view_width, 2);
    set_number(part_base, work_split_part_length, 400);
    set_number(part_base + 1, work_split_part_length, 300);
    set_number(part_base + 1, work_split_part_start, 520);
    jui_engine_frame(&engine);
    uint32_t left = sdk_left(engine.frame.point[node_of(bar_slot)]);
    CHECK(test, sdk_left(engine.frame.point[node_of(part_base)]) == left && sdk_width(engine.frame.size[node_of(part_base)]) == 160);
    CHECK(test, sdk_left(engine.frame.point[node_of(part_base + 1)]) == left + 208 && sdk_width(engine.frame.size[node_of(part_base + 1)]) == 120);
}

static void no_press_no_focus_and_min_width(ctest_t *test) {
    open_bar(default_view_width, 1);
    set_text(bar_slot, work_split_bar_label, "Spending");
    set_number(part_base, work_split_part_length, 1000);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 0);
    uint32_t node = node_of(bar_slot);
    SdkSize small = work_package()->components[work_split_bar].measure(node, sdk_size(too_narrow, default_view_height));
    SdkSize narrow = work_package()->components[work_split_bar].measure(node, sdk_size(60, default_view_height));
    CHECK_EQ_U64(test, sdk_width(small), min_width);
    CHECK_EQ_U64(test, sdk_width(narrow), 60);
    CHECK_EQ_U64(test, work_package()->components[work_split_bar].event(node, sdk_event_press, 0), 0);
}

CTEST_SUITE("split_bar",
            { "heights_follow_the_token", heights_follow_the_token },
            { "round_ends_sit_on_the_first_and_last_piece", round_ends_sit_on_the_first_and_last_piece },
            { "single_piece_has_two_round_ends", single_piece_has_two_round_ends },
            { "framed_is_only_a_line_in_the_tone", framed_is_only_a_line_in_the_tone },
            { "unknown_is_not_zero", unknown_is_not_zero },
            { "known_zeroes_are_not_unknown", known_zeroes_are_not_unknown },
            { "nine_children_leave_the_last_out", nine_children_leave_the_last_out },
            { "spoken_tree_places_drawn_and_undrawn_parts", spoken_tree_places_drawn_and_undrawn_parts },
            { "part_outside_a_bar_is_silent", part_outside_a_bar_is_silent },
            { "start_leaves_a_gap", start_leaves_a_gap },
            { "no_press_no_focus_and_min_width", no_press_no_focus_and_min_width })
