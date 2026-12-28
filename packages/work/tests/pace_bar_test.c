#include <string.h>

#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "packages/work/src/catalog.h"
#include "packages/work/work.h"
#include "records/records.h"

enum {
    basic_catalog = 0,
    work_catalog = 1,
    root_slot = 0,
    part_slot = 1,
    record_bytes = 1024,
    default_view_width = 400,
    default_view_height = 200,
    narrow_width = 60,
    too_narrow = 20,
    min_width = 48
};

static const char work_catalog_name[] = "io.github.simplesoftwareorg.jui.work.v1";
static const char basic_catalog_name[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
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

static void open_pace(uint32_t width) {
    static const uint32_t children[] = {part_slot};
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
    add_component(root_slot, RECORDS_NONE, "root", "Column");
    add_component(part_slot, work_pace_bar, "part", 0);
    RecordsChildren *list = begin_record(records_kind_children);
    list->component = root_slot;
    list->key = RECORDS_NONE;
    list->template = RECORDS_NONE;
    list->count = 1;
    list->key_name = tail_text("children");
    list->list = records_writer_tail(&writer, children, sizeof children);
    finish_record();
}

static void set_text(uint32_t slot, const char *text) {
    RecordsProperty *prop = begin_record(records_kind_property);
    prop->component = part_slot;
    prop->key = slot;
    prop->value = records_value_string;
    prop->text = tail_text(text);
    finish_record();
}

static void set_number(uint32_t slot, double number) {
    RecordsProperty *prop = begin_record(records_kind_property);
    prop->component = part_slot;
    prop->key = slot;
    prop->value = records_value_number;
    prop->number = number;
    finish_record();
}

static void bind_path(uint32_t slot, const char *path) {
    records_program_reset(&program_writer);
    records_program_text(&program_writer, records_op_path, (const uint8_t *)path, text_length(path));
    uint32_t length = records_program_finish(&program_writer, program_buffer, record_bytes);
    RecordsProperty *prop = begin_record(records_kind_property);
    prop->component = part_slot;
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

static const JuiA11y *part_a11y(void) {
    uint32_t row = jui_component_row(&engine.tables, part_slot);
    for (uint32_t index = 0; index < engine.frame.a11y_count; index++) {
        if (engine.frame.row[engine.frame.a11y[index].node] == row) {
            return &engine.frame.a11y[index];
        }
    }
    return 0;
}

static bool a11y_value_is(const char *expected) {
    const JuiA11y *entry = part_a11y();
    uint32_t length = text_length(expected);
    if (entry == 0) {
        return false;
    }
    JuiBytes bytes = jui_frame_text(&engine.frame, entry->value_offset, entry->value_length);
    return bytes.length == length && memcmp(bytes.bytes, expected, length) == 0;
}

static bool a11y_description_is(const char *expected) {
    const JuiA11y *entry = part_a11y();
    uint32_t length = text_length(expected);
    if (entry == 0) {
        return false;
    }
    for (uint32_t index = 0; index < engine.frame.description_count; index++) {
        const JuiDescription *note = &engine.frame.descriptions[index];
        if (note->node == entry->node) {
            JuiBytes bytes = jui_frame_text(&engine.frame, note->offset, note->length);
            return bytes.length == length && memcmp(bytes.bytes, expected, length) == 0;
        }
    }
    return length == 0;
}

static uint32_t fill_count(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        if (engine.frame.draws[index].kind == jui_draw_fill) {
            count += 1;
        }
    }
    return count;
}

static bool bar_round_bounds(uint32_t *left_out, uint32_t *top_out, uint32_t *width_out, uint32_t *height_out) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind != jui_draw_stroke || ((draw->size >> sdk_pen_cap_shift) & sdk_pen_style_mask) != sdk_cap_round) {
            continue;
        }
        uint32_t pen = draw->size & sdk_pen_width_mask;
        uint32_t first = sdk_left(engine.frame.points[draw->text_offset]);
        uint32_t second = sdk_left(engine.frame.points[draw->text_offset + 1]);
        uint32_t least = first < second ? first : second;
        uint32_t most = first > second ? first : second;
        uint32_t top = sdk_top(engine.frame.points[draw->text_offset]) - pen / 2;
        *left_out = (least - pen / 2) / sdk_path_unit;
        *top_out = top / sdk_path_unit;
        *width_out = (most - least + pen) / sdk_path_unit;
        *height_out = pen / sdk_path_unit;
        return true;
    }
    return false;
}

static uint32_t track_rect(uint32_t *left_out, uint32_t *width_out) {
    uint32_t top = 0;
    uint32_t height = 0;
    return bar_round_bounds(left_out, &top, width_out, &height);
}

static bool draw_points_inside(const JuiDraw *draw, uint32_t min_x, uint32_t max_x) {
    for (uint32_t index = 0; index < draw->text_length; index++) {
        uint32_t left = sdk_left(engine.frame.points[draw->text_offset + index]);
        if (left < min_x || left > max_x) {
            return false;
        }
    }
    return draw->text_length > 0;
}

static bool all_shape_points_inside(uint32_t bar_left, uint32_t bar_width) {
    uint32_t min_x = bar_left * sdk_path_unit;
    uint32_t max_x = (bar_left + bar_width) * sdk_path_unit;
    bool seen = false;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind != jui_draw_fill && draw->kind != jui_draw_stroke) {
            continue;
        }
        if (!draw_points_inside(draw, min_x, max_x)) {
            return false;
        }
        seen = true;
    }
    return seen;
}

static uint32_t fill_points(void) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->kind == jui_draw_fill) {
            return draw->text_length;
        }
    }
    return 0;
}

static void round_ends_and_a_narrow_fill_stay_inside_the_bar(ctest_t *test) {
    open_pace(default_view_width);
    set_text(work_pace_bar_label, "Quota");
    set_number(work_pace_bar_value, 0);
    jui_engine_frame(&engine);
    uint32_t left = 0;
    uint32_t top = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    CHECK(test, bar_round_bounds(&left, &top, &width, &height));
    CHECK(test, bar_round_bounds(&left, &top, &width, &height) && height > 0);

    open_pace(default_view_width);
    set_text(work_pace_bar_label, "Quota");
    set_number(work_pace_bar_value, 500);
    jui_engine_frame(&engine);
    CHECK(test, bar_round_bounds(&left, &top, &width, &height));
    CHECK(test, fill_points() > 2);

    open_pace(default_view_width);
    set_text(work_pace_bar_label, "Quota");
    set_number(work_pace_bar_value, 20);
    jui_engine_frame(&engine);
    CHECK(test, bar_round_bounds(&left, &top, &width, &height));
    CHECK(test, all_shape_points_inside(left, width));
    CHECK(test, fill_points() > 2);
}

static uint64_t run_case(const char *extra_text, bool bind_null, bool has_zero) {
    open_pace(default_view_width);
    set_text(work_pace_bar_label, "Tokens");
    if (extra_text != 0) {
        set_text(work_pace_bar_text, extra_text);
    }
    if (bind_null) {
        bind_path(work_pace_bar_value, "/used");
        set_data_null("/used");
    } else if (has_zero) {
        set_number(work_pace_bar_value, 0);
    }
    jui_engine_frame(&engine);
    return engine.frame.digest;
}

static void check_plain_unknown_and_zero(ctest_t *test) {
    uint64_t missing_digest = run_case(0, false, false);
    CHECK(test, fill_count() == 1);
    CHECK(test, a11y_value_is("unknown"));
    CHECK(test, part_a11y() != 0);
    CHECK_EQ_U64(test, part_a11y()->role, sdk_role_progressbar);

    uint64_t null_digest = run_case(0, true, false);
    CHECK(test, fill_count() == 1);
    CHECK(test, a11y_value_is("unknown"));

    uint64_t zero_digest = run_case(0, false, true);
    CHECK(test, fill_count() == 0);
    CHECK(test, a11y_value_is("0%"));
    CHECK(test, missing_digest != zero_digest);
    CHECK(test, null_digest != zero_digest);
}

static void unknown_is_not_zero(ctest_t *test) {
    check_plain_unknown_and_zero(test);

    uint64_t missing_text_digest = run_case("Pending", false, false);
    CHECK(test, fill_count() == 1);
    CHECK(test, a11y_value_is("unknown"));
    CHECK(test, a11y_description_is("Pending"));

    uint64_t zero_text_digest = run_case("Pending", false, true);
    CHECK(test, fill_count() == 0);
    CHECK(test, a11y_value_is("Pending"));
    CHECK(test, a11y_description_is(""));
    CHECK(test, missing_text_digest != zero_text_digest);
}

static void clamped_values_stay_inside_the_bar(ctest_t *test) {
    static const double values[] = {-5, 0, 1000, 1700};
    static const char *const spoken[] = {"0%", "0%", "100%", "170%"};
    for (uint32_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        uint32_t bar_left = 0;
        uint32_t bar_width = 0;
        open_pace(default_view_width);
        set_text(work_pace_bar_label, "Quota");
        set_number(work_pace_bar_value, values[index]);
        set_number(work_pace_bar_due, values[index]);
        set_number(work_pace_bar_goal, values[index]);
        set_number(work_pace_bar_forecast, values[index]);
        jui_engine_frame(&engine);
        CHECK(test, track_rect(&bar_left, &bar_width) == 1);
        CHECK(test, all_shape_points_inside(bar_left, bar_width));
        CHECK(test, a11y_value_is(spoken[index]));
    }
}

static void narrow_wraps_text_below_label(ctest_t *test) {
    open_pace(narrow_width);
    set_text(work_pace_bar_label, "Tokens this week");
    set_text(work_pace_bar_text, "71 %, should be 68");
    jui_engine_frame(&engine);
    uint32_t found = 0;
    const JuiDraw *texts[2] = {0, 0};
    for (uint32_t index = 0; index < engine.frame.draw_count && found < 2; index++) {
        if (engine.frame.draws[index].kind == jui_draw_text) {
            texts[found++] = &engine.frame.draws[index];
        }
    }
    CHECK_EQ_U64(test, found, 2);
    CHECK(test, sdk_top(texts[1]->point) >= sdk_top(texts[0]->point) + sdk_height(texts[0]->size));

    open_pace(default_view_width);
    set_text(work_pace_bar_label, "Tokens");
    set_text(work_pace_bar_text, "71%");
    jui_engine_frame(&engine);
    found = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count && found < 2; index++) {
        if (engine.frame.draws[index].kind == jui_draw_text) {
            texts[found++] = &engine.frame.draws[index];
        }
    }
    CHECK_EQ_U64(test, found, 2);
    CHECK_EQ_U64(test, sdk_top(texts[0]->point), sdk_top(texts[1]->point));
    CHECK(test, sdk_left(texts[1]->point) + sdk_width(texts[1]->size) == default_view_width);
}

static void no_action_no_focus_and_min_width(ctest_t *test) {
    open_pace(default_view_width);
    set_text(work_pace_bar_label, "Tokens");
    set_number(work_pace_bar_value, 500);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.target_count, 0);
    SdkSize measured_small = work_package()->components[work_pace_bar].measure(engine.frame.a11y[0].node, sdk_size(too_narrow, default_view_height));
    SdkSize measured_narrow = work_package()->components[work_pace_bar].measure(engine.frame.a11y[0].node, sdk_size(narrow_width, default_view_height));
    CHECK_EQ_U64(test, sdk_width(measured_small), min_width);
    CHECK_EQ_U64(test, sdk_width(measured_narrow), narrow_width);
    CHECK_EQ_U64(test, work_package()->components[work_pace_bar].event(engine.frame.a11y[0].node, sdk_event_press, 0), 0);
}

static uint32_t text_count(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        count += engine.frame.draws[index].kind == jui_draw_text;
    }
    return count;
}

static uint32_t part_height(void) {
    uint32_t row = jui_component_row(&engine.tables, part_slot);
    uint32_t node = 0;
    while (engine.frame.row[node] != row) {
        node += 1;
    }
    return sdk_height(engine.frame.size[node]);
}

static void without_words_only_the_bar_is_drawn(ctest_t *test) {
    open_pace(default_view_width);
    set_text(work_pace_bar_label, "Tokens");
    set_number(work_pace_bar_value, 500);
    jui_engine_frame(&engine);
    uint32_t with_words = part_height();
    CHECK_EQ_U64(test, text_count(), 2);

    open_pace(default_view_width);
    set_text(work_pace_bar_label, "");
    set_number(work_pace_bar_value, 500);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_count(), 0);
    CHECK_EQ_U64(test, fill_count(), 1);
    CHECK(test, part_a11y() == 0);
    CHECK(test, part_height() * 2 < with_words);

    set_text(work_pace_bar_text, "71%");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_count(), 1);
    CHECK(test, a11y_value_is("71%"));
}

CTEST_SUITE("pace_bar",
            {"round_ends_and_a_narrow_fill_stay_inside_the_bar", round_ends_and_a_narrow_fill_stay_inside_the_bar},
            {"clamped_values_stay_inside_the_bar", clamped_values_stay_inside_the_bar},
            {"narrow_wraps_text_below_label", narrow_wraps_text_below_label},
            {"no_action_no_focus_and_min_width", no_action_no_focus_and_min_width},
            {"unknown_is_not_zero", unknown_is_not_zero},
            {"without_words_only_the_bar_is_drawn", without_words_only_the_bar_is_drawn})
