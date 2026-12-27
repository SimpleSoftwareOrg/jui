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
    icon_check = 8,
    buffer_bytes = 32768,
    narrow_width = 120,
    wide_width = 360,
    viewport_height = 640,
    second_ms = 1000,
    since_start_ms = 1000000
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

static void open_scene(ctest_t *test, uint32_t width, uint32_t height) {
    sequence = 1;
    jui_engine_init(&engine);
    register_catalog(test, basic_slot, basic_id, 0);
    register_catalog(test, table_slot, table_id, table_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, table_package()), jui_package_ok);
    RecordsWriter writer;
    RecordsSurfaceCreate *surface = start_record(&writer, records_kind_surface_create);
    surface->surface = 0;
    surface->catalog = table_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply_record(&writer, test);
    RecordsViewport *viewport = start_record(&writer, records_kind_viewport);
    viewport->width = width;
    viewport->height = height;
    viewport->scale = jui_scale_unit;
    apply_record(&writer, test);
}

static void add_table_node(ctest_t *test, uint32_t slot, uint32_t type, const char *name) {
    RecordsWriter writer;
    RecordsComponent *record = start_record(&writer, records_kind_component);
    record->surface = 0; record->component = slot; record->catalog = table_slot; record->type = type;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, "", 0);
    apply_record(&writer, test);
}

static void add_basic_node(ctest_t *test, uint32_t slot, const char *name, const char *type_name) {
    RecordsWriter writer;
    RecordsComponent *record = start_record(&writer, records_kind_component);
    record->surface = 0; record->component = slot; record->catalog = basic_slot; record->type = 0;
    record->component_id = records_writer_tail(&writer, name, (uint32_t)strlen(name));
    record->type_name = records_writer_tail(&writer, type_name, (uint32_t)strlen(type_name));
    apply_record(&writer, test);
}

static void add_children(ctest_t *test, uint32_t parent, const uint32_t *children, uint32_t count) {
    RecordsWriter writer;
    RecordsChildren *record = start_record(&writer, records_kind_children);
    record->surface = 0; record->component = parent; record->key = RECORDS_NONE; record->template = RECORDS_NONE; record->count = count;
    record->key_name = records_writer_tail(&writer, "children", 8);
    record->list = records_writer_tail(&writer, children, count * (uint32_t)sizeof children[0]);
    apply_record(&writer, test);
}

static void set_child(ctest_t *test, uint32_t parent, uint32_t child) {
    RecordsWriter writer;
    RecordsChildren *record = start_record(&writer, records_kind_children);
    record->surface = 0; record->component = parent; record->key = RECORDS_NONE; record->template = RECORDS_NONE; record->count = 1;
    record->key_name = records_writer_tail(&writer, "child", 5);
    record->list = records_writer_tail(&writer, &child, sizeof child);
    apply_record(&writer, test);
}

static void set_text(ctest_t *test, uint32_t slot, uint32_t key, const char *text) {
    RecordsWriter writer;
    RecordsProperty *record = start_record(&writer, records_kind_property);
    record->surface = 0; record->component = slot; record->key = key; record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply_record(&writer, test);
}

static void set_number(ctest_t *test, uint32_t slot, uint32_t key, double number) {
    RecordsWriter writer;
    RecordsProperty *record = start_record(&writer, records_kind_property);
    record->surface = 0; record->component = slot; record->key = key; record->value = records_value_number;
    record->number = number;
    apply_record(&writer, test);
}

static void set_wall(ctest_t *test, uint64_t wall_ms) {
    RecordsWriter writer;
    RecordsFrame *frame = start_record(&writer, records_kind_frame);
    frame->time = wall_ms * second_ms;
    frame->wall = wall_ms;
    frame->frame = sequence;
    apply_record(&writer, test);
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

static uint32_t count_icons(uint32_t node, uint32_t *first_index) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->node == node && draw->kind == jui_draw_icon) {
            if (count == 0 && first_index != 0) {
                *first_index = index;
            }
            count++;
        }
    }
    return count;
}

static uint32_t count_texts(uint32_t node, uint32_t *indices, uint32_t cap) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->node == node && draw->kind == jui_draw_text && count < cap) {
            indices[count] = index;
            count++;
        }
    }
    return count;
}

static const JuiA11y *a11y_of(ctest_t *test, uint32_t node) {
    for (uint32_t index = 0; index < engine.frame.a11y_count; index++) {
        if (engine.frame.a11y[index].node == node) {
            return &engine.frame.a11y[index];
        }
    }
    CHECK(test, false);
    return 0;
}

static const JuiDescription *description_of(uint32_t node) {
    for (uint32_t index = 0; index < engine.frame.description_count; index++) {
        if (engine.frame.descriptions[index].node == node) {
            return &engine.frame.descriptions[index];
        }
    }
    return 0;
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

static TestBox box_of_draw(const JuiDraw *draw) {
    return (TestBox){sdk_left(draw->point), sdk_top(draw->point), sdk_width(draw->size), sdk_height(draw->size)};
}

static bool boxes_overlap(TestBox first, TestBox second) {
    return first.left < second.left + second.width && second.left < first.left + first.width &&
           first.top < second.top + second.height && second.top < first.top + first.height;
}

static void check_inside(ctest_t *test, uint32_t node, TestBox box) {
    uint32_t node_left = sdk_left(engine.frame.point[node]);
    uint32_t node_top = sdk_top(engine.frame.point[node]);
    uint32_t node_width = sdk_width(engine.frame.size[node]);
    uint32_t node_height = sdk_height(engine.frame.size[node]);
    CHECK(test, box.left >= node_left);
    CHECK(test, box.top >= node_top);
    CHECK(test, box.left + box.width <= node_left + node_width);
    CHECK(test, box.top + box.height <= node_top + node_height);
}

static bool fill_bounds(uint32_t node, TestBox *out) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        if (draw->node != node || draw->kind != jui_draw_fill || draw->text_length == 0) {
            continue;
        }
        uint32_t min_x = UINT32_MAX;
        uint32_t min_y = UINT32_MAX;
        uint32_t max_x = 0;
        uint32_t max_y = 0;
        for (uint32_t place = 0; place < draw->text_length; place++) {
            SdkPoint point = engine.frame.points[draw->text_offset + place];
            uint32_t pos_x = sdk_left(point) / sdk_path_unit;
            uint32_t pos_y = sdk_top(point) / sdk_path_unit;
            min_x = pos_x < min_x ? pos_x : min_x;
            min_y = pos_y < min_y ? pos_y : min_y;
            max_x = pos_x > max_x ? pos_x : max_x;
            max_y = pos_y > max_y ? pos_y : max_y;
        }
        *out = (TestBox){min_x, min_y, max_x - min_x, max_y - min_y};
        return true;
    }
    return false;
}

static void check_passed_visuals(ctest_t *test, uint32_t node, uint32_t base) {
    uint32_t want_tone = sdk_tone_success << sdk_text_tone_shift;
    uint32_t texts[8];
    uint32_t text_count = count_texts(node, texts, 8);
    CHECK_EQ_U64(test, text_count, 4);
    for (uint32_t index = 1; index < text_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[texts[index]];
        CHECK_EQ_U64(test, draw->style & (sdk_text_masked - 1), base);
        CHECK_EQ_U64(test, draw->style & sdk_text_tones, want_tone);
    }
    uint32_t icon_idx = 0;
    CHECK_EQ_U64(test, count_icons(node, &icon_idx), 1);
    const JuiDraw *icon = &engine.frame.draws[icon_idx];
    uint32_t side = sdk_token(sdk_token_icon_size);
    CHECK_EQ_U64(test, icon->style >> sdk_pack_shift, icon_check);
    CHECK_EQ_U64(test, icon->style & sdk_text_tones, want_tone);
    CHECK_EQ_U64(test, sdk_width(icon->size), side);
    CHECK_EQ_U64(test, sdk_height(icon->size), side);
    check_inside(test, node, box_of_draw(icon));
    const JuiDraw *suffix = &engine.frame.draws[texts[3]];
    CHECK(test, sdk_left(icon->point) >= sdk_left(suffix->point) + sdk_width(suffix->size));
}

static void check_plain_state(ctest_t *test, uint32_t node, uint32_t base, uint32_t status) {
    CHECK_EQ_U64(test, count_icons(node, 0), 0);
    uint32_t texts[8];
    uint32_t text_count = count_texts(node, texts, 8);
    CHECK_EQ_U64(test, text_count, 4);
    for (uint32_t index = 1; index < text_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[texts[index]];
        CHECK_EQ_U64(test, draw->style & (sdk_text_masked - 1), base);
        CHECK_EQ_U64(test, draw->style & sdk_text_tones, 0);
    }
    bool want_invalid = status == table_statistic_status_failed;
    CHECK_EQ_U64(test, (a11y_of(test, node)->flags & sdk_a11y_invalid) != 0, want_invalid);
    check_description(test, node, want_invalid ? "failed" : 0);
}

static void add_labeled_stat(ctest_t *test, uint32_t slot, const char *title, uint32_t status) {
    add_table_node(test, slot, table_statistic, slot == 0 ? "root" : title);
    set_text(test, slot, table_statistic_title, title);
    set_number(test, slot, table_statistic_value, slot + 1);
    set_number(test, slot, table_statistic_status, status);
}

static void passed_draws_sign_once_at_default_and_120(ctest_t *test) {
    open_scene(test, wide_width, viewport_height);
    add_labeled_stat(test, 0, "Checks", table_statistic_status_passed);
    set_text(test, 0, table_statistic_prefix, "+");
    set_text(test, 0, table_statistic_suffix, "%");
    paint(test);
    check_passed_visuals(test, node_of(test, 0), sdk_style_heading);
    CHECK_EQ_U64(test, a11y_of(test, node_of(test, 0))->flags & sdk_a11y_invalid, 0);
    check_description(test, node_of(test, 0), "passed");

    open_scene(test, narrow_width, viewport_height);
    add_labeled_stat(test, 0, "Checks", table_statistic_status_passed);
    set_number(test, 0, table_statistic_value, 123);
    set_text(test, 0, table_statistic_prefix, "E");
    set_text(test, 0, table_statistic_suffix, "k");
    paint(test);
    check_passed_visuals(test, node_of(test, 0), sdk_style_heading);
    check_description(test, node_of(test, 0), "passed");
}

static void none_and_failed_draw_without_sign(ctest_t *test) {
    open_scene(test, wide_width, viewport_height);
    add_labeled_stat(test, 0, "Checks", table_statistic_status_none);
    set_text(test, 0, table_statistic_prefix, "+");
    set_text(test, 0, table_statistic_suffix, "%");
    paint(test);
    check_plain_state(test, node_of(test, 0), sdk_style_heading, table_statistic_status_none);

    set_number(test, 0, table_statistic_status, table_statistic_status_failed);
    paint(test);
    check_plain_state(test, node_of(test, 0), sdk_style_heading_error, table_statistic_status_failed);
}

static void check_no_overlap_with_trend(ctest_t *test, uint32_t width, double value) {
    open_scene(test, width, viewport_height);
    add_labeled_stat(test, 0, "Sales", table_statistic_status_passed);
    set_number(test, 0, table_statistic_value, value);
    set_text(test, 0, table_statistic_prefix, "\xE2\x82\xAC");
    set_text(test, 0, table_statistic_suffix, "k");
    set_number(test, 0, table_statistic_trend, table_statistic_trend_up);
    paint(test);
    uint32_t node = node_of(test, 0);
    uint32_t texts[8];
    uint32_t icon_idx = 0;
    TestBox tri = {0};
    CHECK_EQ_U64(test, count_texts(node, texts, 8), 4);
    CHECK_EQ_U64(test, count_icons(node, &icon_idx), 1);
    CHECK(test, fill_bounds(node, &tri));
    TestBox icon = box_of_draw(&engine.frame.draws[icon_idx]);
    TestBox figure = box_of_draw(&engine.frame.draws[texts[2]]);
    TestBox suffix = box_of_draw(&engine.frame.draws[texts[3]]);
    check_inside(test, node, box_of_draw(&engine.frame.draws[texts[1]]));
    check_inside(test, node, figure);
    check_inside(test, node, suffix);
    check_inside(test, node, icon);
    check_inside(test, node, tri);
    CHECK(test, !boxes_overlap(icon, figure));
    CHECK(test, !boxes_overlap(icon, suffix));
    CHECK(test, !boxes_overlap(icon, tri));
    CHECK(test, !boxes_overlap(tri, figure));
    check_description(test, node, "up, passed");
}

static void passed_with_trend_prefix_suffix_cases(ctest_t *test) {
    check_no_overlap_with_trend(test, narrow_width, 123);
    check_no_overlap_with_trend(test, wide_width, 123456789012.0);
}

static void failed_with_trend_down_speaks_both(ctest_t *test) {
    open_scene(test, wide_width, viewport_height);
    add_labeled_stat(test, 0, "Errors", table_statistic_status_failed);
    set_number(test, 0, table_statistic_trend, table_statistic_trend_down);
    paint(test);
    uint32_t node = node_of(test, 0);
    CHECK(test, (a11y_of(test, node)->flags & sdk_a11y_invalid) != 0);
    check_description(test, node, "down, failed");
    CHECK_EQ_U64(test, count_icons(node, 0), 0);
}

static void passed_with_since_moves_sign_over_65s(ctest_t *test) {
    static const uint64_t ticks[] = {0, 1, 10, 65, 600, 3600};
    open_scene(test, wide_width, viewport_height);
    add_labeled_stat(test, 0, "Elapsed", table_statistic_status_passed);
    set_number(test, 0, table_statistic_since, (double)since_start_ms);
    for (uint32_t index = 0; index < sizeof ticks / sizeof ticks[0]; index++) {
        set_wall(test, since_start_ms + ticks[index] * second_ms);
        paint(test);
        uint32_t node = node_of(test, 0);
        uint32_t texts[8];
        uint32_t icon_idx = 0;
        CHECK_EQ_U64(test, count_texts(node, texts, 8), 2);
        CHECK_EQ_U64(test, count_icons(node, &icon_idx), 1);
        TestBox figure = box_of_draw(&engine.frame.draws[texts[1]]);
        TestBox icon = box_of_draw(&engine.frame.draws[icon_idx]);
        CHECK(test, icon.left >= figure.left + figure.width);
        check_inside(test, node, icon);
    }
}

static void passed_in_description_item_fits_line(ctest_t *test) {
    open_scene(test, wide_width, viewport_height);
    add_table_node(test, 0, table_descriptions, "root");
    add_table_node(test, 1, table_description_item, "item");
    set_text(test, 1, table_description_item_label, "Checks");
    add_table_node(test, 2, table_statistic, "stat");
    set_number(test, 2, table_statistic_value, 42);
    set_number(test, 2, table_statistic_status, table_statistic_status_passed);
    uint32_t items[] = {1};
    add_children(test, 0, items, 1);
    set_child(test, 1, 2);
    paint(test);
    uint32_t node = node_of(test, 2);
    uint32_t texts[8];
    uint32_t icon_idx = 0;
    CHECK_EQ_U64(test, count_texts(node, texts, 8), 1);
    CHECK_EQ_U64(test, count_icons(node, &icon_idx), 1);
    const JuiDraw *figure = &engine.frame.draws[texts[0]];
    CHECK_EQ_U64(test, figure->style & (sdk_text_masked - 1), sdk_style_strong);
    CHECK_EQ_U64(test, figure->style & sdk_text_tones, sdk_tone_success << sdk_text_tone_shift);
    TestBox icon = box_of_draw(&engine.frame.draws[icon_idx]);
    CHECK(test, icon.height <= sdk_height(figure->size));
    CHECK(test, icon.top >= sdk_top(figure->point));
    CHECK(test, icon.top + icon.height <= sdk_top(figure->point) + sdk_height(figure->size));
    check_inside(test, node, icon);
}

static void status_changes_on_open_page_leave_nothing(ctest_t *test) {
    open_scene(test, wide_width, viewport_height);
    add_labeled_stat(test, 0, "Checks", table_statistic_status_none);
    set_text(test, 0, table_statistic_prefix, "+");
    set_text(test, 0, table_statistic_suffix, " ok");
    paint(test);
    check_plain_state(test, node_of(test, 0), sdk_style_heading, table_statistic_status_none);
    set_number(test, 0, table_statistic_status, table_statistic_status_passed);
    paint(test);
    check_passed_visuals(test, node_of(test, 0), sdk_style_heading);
    check_description(test, node_of(test, 0), "passed");
    set_number(test, 0, table_statistic_status, table_statistic_status_failed);
    paint(test);
    check_plain_state(test, node_of(test, 0), sdk_style_heading_error, table_statistic_status_failed);
    set_number(test, 0, table_statistic_status, table_statistic_status_none);
    paint(test);
    check_plain_state(test, node_of(test, 0), sdk_style_heading, table_statistic_status_none);
}

static void three_statistics_in_row_keep_own_state(ctest_t *test) {
    open_scene(test, wide_width, viewport_height);
    add_basic_node(test, 0, "root", "Row");
    add_labeled_stat(test, 1, "None", table_statistic_status_none);
    add_labeled_stat(test, 2, "Passed", table_statistic_status_passed);
    add_labeled_stat(test, 3, "Failed", table_statistic_status_failed);
    uint32_t children[] = {1, 2, 3};
    add_children(test, 0, children, 3);
    paint(test);
    uint32_t none_node = node_of(test, 1);
    uint32_t passed_node = node_of(test, 2);
    uint32_t failed_node = node_of(test, 3);
    CHECK_EQ_U64(test, count_icons(none_node, 0), 0);
    CHECK_EQ_U64(test, count_icons(passed_node, 0), 1);
    CHECK_EQ_U64(test, count_icons(failed_node, 0), 0);
    check_description(test, none_node, 0);
    check_description(test, passed_node, "passed");
    check_description(test, failed_node, "failed");
    CHECK_EQ_U64(test, a11y_of(test, none_node)->flags & sdk_a11y_invalid, 0);
    CHECK_EQ_U64(test, a11y_of(test, passed_node)->flags & sdk_a11y_invalid, 0);
    CHECK(test, (a11y_of(test, failed_node)->flags & sdk_a11y_invalid) != 0);
}

static void passed_at_120_wraps_sign_below_when_wide(ctest_t *test) {
    static const uint32_t kids[] = {1, 2};
    for (uint32_t trended = 0; trended < 2; trended++) {
        open_scene(test, narrow_width, viewport_height);
        add_basic_node(test, 0, "root", "Column");
        add_labeled_stat(test, 1, "Sales", table_statistic_status_passed);
        set_number(test, 1, table_statistic_value, 123456789012.0);
        set_text(test, 1, table_statistic_suffix, "k");
        set_number(test, 1, table_statistic_trend, trended ? table_statistic_trend_up : table_statistic_trend_none);
        add_labeled_stat(test, 2, "Next", table_statistic_status_none);
        add_children(test, 0, kids, 2);
        paint(test);
        uint32_t node = node_of(test, 1);
        uint32_t texts[8] = {0}, icon_idx = 0;
        TestBox tri = {0};
        CHECK(test, count_icons(node, &icon_idx) == 1 && count_texts(node, texts, 8) >= 3);
        TestBox icon = box_of_draw(&engine.frame.draws[icon_idx]);
        check_inside(test, node, icon);
        CHECK(test, icon.top >= sdk_top(engine.frame.draws[texts[1]].point) + sdk_height(engine.frame.draws[texts[1]].size));
        CHECK(test, sdk_top(engine.frame.point[node_of(test, 2)]) >= icon.top + icon.height);
        CHECK_EQ_U64(test, fill_bounds(node, &tri), trended);
        CHECK(test, trended == 0 || tri.left >= icon.left + icon.width);
        check_inside(test, node, trended ? tri : icon);
    }
}

CTEST_SUITE("table_status",
            { "passed_draws_sign_once_at_default_and_120", passed_draws_sign_once_at_default_and_120 },
            { "none_and_failed_draw_without_sign", none_and_failed_draw_without_sign },
            { "passed_with_trend_prefix_suffix_cases", passed_with_trend_prefix_suffix_cases },
            { "failed_with_trend_down_speaks_both", failed_with_trend_down_speaks_both },
            { "passed_with_since_moves_sign_over_65s", passed_with_since_moves_sign_over_65s },
            { "passed_in_description_item_fits_line", passed_in_description_item_fits_line },
            { "status_changes_on_open_page_leave_nothing", status_changes_on_open_page_leave_nothing },
            { "three_statistics_in_row_keep_own_state", three_statistics_in_row_keep_own_state },
            { "passed_at_120_wraps_sign_below_when_wide", passed_at_120_wraps_sign_below_when_wide })
