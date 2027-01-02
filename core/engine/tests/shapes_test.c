#include "ctest/ctest.h"
#include "kit.h"

#include "core/frame/motion.h"

enum {
    slot_root,
    slot_plot,
    plot_catalog = 1,
    plot_hash = 0x5eed1234,
    plot_width = 120,
    plot_height = 40,
    quarter = sdk_path_unit,
    blue = 0x1677ffffu,
    pen = 6 | sdk_cap_round << sdk_pen_cap_shift | sdk_join_round << sdk_pen_join_shift
};

static JuiEngine engine;
static uint32_t extra_points;
static bool layered;
static uint32_t listed;
static uint32_t unlisted;
static int32_t values[4];
static bool wide;

static SdkSize plot_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(plot_width, plot_height) : 0;
}

static uint32_t line_from(SdkPoint point) {
    uint32_t left = sdk_left(point) * quarter;
    uint32_t top = sdk_top(point) * quarter;
    uint32_t first = sdk_path_point(sdk_point(left, top + plot_height * quarter));
    (void)sdk_path_point(sdk_point(left + plot_width * quarter / 2, top));
    (void)sdk_path_point(sdk_point(left + plot_width * quarter, top + plot_height * quarter / 2));
    return first;
}

static void values_paint(SdkPoint point) {
    sdk_value_draw(-1234, 2, point, sdk_style_caption);
    sdk_value_draw(12300, sdk_format_compact, point, sdk_style_caption);
    sdk_value_draw(4500000, sdk_format_compact, point, sdk_style_caption);
    sdk_value_draw(50, sdk_format_percent, point, sdk_style_caption);
    sdk_value_draw(-2147483647 - 1, 0, point, sdk_style_caption);
}

static void figures_paint(SdkNode node, SdkPoint point) {
    for (uint32_t item = 0; item < 7; item++) {
        uint32_t figure = sdk_figure(node, 0, item, item == 5 ? sdk_format_compact : 0);
        sdk_text_draw_width(node, figure, point, sdk_style_body | sdk_text_one_line | sdk_text_uncut);
    }
}

static uint32_t count_past_the_slots(SdkNode node) {
    uint32_t counted = 0;
    for (uint32_t base = sdk_slot_count; base <= sdk_option_slot_mask; base++) {
        counted += sdk_list_count(node, base) + sdk_list_count(node, base | ~(uint32_t)sdk_option_slot_mask) + sdk_list_count(sdk_node_none, base);
    }
    return counted;
}

static void plot_paint(SdkNode node, SdkPoint point, SdkSize size) {
    listed = sdk_list_count(node, 0) + sdk_list_count(node, 1) + sdk_list_count(node, sdk_slot_count);
    unlisted = count_past_the_slots(node);
    for (uint32_t index = 0; index < 4; index++) {
        values[index] = sdk_list_value(node, 0, index);
    }
    values_paint(point);
    if (wide) {
        figures_paint(node, point);
    }
    sdk_item_draw(node, sdk_point(1, 1), point, sdk_style_body);
    sdk_item_draw(node, sdk_point(1, 7), point, sdk_style_body);
    sdk_clip(node, point, size);
    uint32_t first = line_from(point);
    sdk_stroke(first, 3, blue, pen);
    sdk_area(first, 3, (sdk_top(point) + plot_height) * quarter | 0u << sdk_area_fade_shift, blue);
    sdk_fill(first, 3, blue);
    sdk_arc(sdk_point(sdk_left(point) * quarter, sdk_top(point) * quarter), sdk_point(80, 40), sdk_point(0, sdk_turn_whole / 4), blue);
    sdk_stroke(first, 4, blue, pen);
    sdk_stroke(sdk_path_none, 2, blue, pen);
    for (uint32_t index = 0; index < extra_points; index++) {
        (void)sdk_path_point(point);
    }
    if (layered) {
        sdk_layer(node);
        sdk_rect(point, size, sdk_box_card);
    }
}

static const SdkComponent plot_components[] = {{0, plot_measure, plot_paint, 0, 0}};
static const SdkPackage plot = {.abi_hash = sdk_abi_hash, .catalog_hash = plot_hash, .component_count = 1, .components = plot_components};

static void wide_values(void) {
    kit_data_number(&engine, "/values/0", 3000000000.0);
    kit_data_number(&engine, "/values/1", -9007199254740991.0);
    kit_data_number(&engine, "/values/2", 9007199254740992.0);
    kit_data_text(&engine, "/values/3", "soon");
    kit_data_number(&engine, "/values/4", 2500000000000.0);
}

static void screen(uint32_t points, bool layer) {
    static const uint32_t root[] = {slot_plot};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, plot_catalog, "https://example.org/plot.json", plot_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_plot, plot_catalog, 0);
    (void)jui_engine_register(&engine, &plot);
    kit_data_container(&engine, "/values", records_value_array);
    kit_data_number(&engine, "/values/0", 12.4);
    kit_data_number(&engine, "/values/1", -3);
    kit_data_number(&engine, "/values/2", 7.5);
    if (wide) {
        wide_values();
    }
    kit_slot_bound(&engine, slot_plot, 0, "/values");
    kit_data_container(&engine, "/labels", records_value_array);
    kit_data_text(&engine, "/labels/0", "Mon");
    kit_data_text(&engine, "/labels/1", "Tue");
    kit_slot_bound(&engine, slot_plot, 1, "/labels");
    extra_points = points;
    layered = layer;
    jui_engine_frame(&engine);
}

static const JuiDraw *draw_of(uint32_t kind, uint32_t nth) {
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        if (engine.frame.draws[index].kind == kind && nth-- == 0) {
            return &engine.frame.draws[index];
        }
    }
    return 0;
}

static void shapes_are_drawn_from_the_point_pool(ctest_t *test) {
    screen(0, false);
    CHECK_EQ_U64(test, engine.frame.point_count, 3);
    const JuiDraw *stroke = draw_of(jui_draw_stroke, 0);
    CHECK(test, stroke != 0);
    CHECK_EQ_U64(test, stroke->text_offset, 0);
    CHECK_EQ_U64(test, stroke->text_length, 3);
    CHECK_EQ_U64(test, stroke->size, pen);
    CHECK_EQ_U64(test, stroke->style, blue);
    CHECK(test, draw_of(jui_draw_area, 0) != 0);
    CHECK(test, draw_of(jui_draw_fill, 0) != 0);
}

static void an_arc_keeps_its_centre_radii_and_turns(ctest_t *test) {
    screen(0, false);
    const JuiDraw *arc = draw_of(jui_draw_arc, 0);
    CHECK(test, arc != 0);
    CHECK_EQ_U64(test, arc->size, sdk_point(80, 40));
    CHECK_EQ_U64(test, arc->text_offset, sdk_point(0, sdk_turn_whole / 4));
}

static void paths_past_the_pool_are_skipped(ctest_t *test) {
    screen(0, false);
    CHECK(test, draw_of(jui_draw_stroke, 1) == 0);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void a_full_pool_refuses_points(ctest_t *test) {
    screen(jui_point_cap, false);
    CHECK_EQ_U64(test, engine.frame.point_count, jui_point_cap);
    CHECK_EQ_U64(test, engine.frame.refused, 3);
}

static void points_change_the_digest(ctest_t *test) {
    screen(0, false);
    uint64_t plain = jui_frame_digest(&engine.frame);
    screen(1, false);
    CHECK(test, jui_frame_digest(&engine.frame) != plain);
}

static uint64_t digest_with(uint32_t index, uint32_t offset) {
    engine.frame.draws[index].text_offset = offset;
    return jui_frame_digest(&engine.frame);
}

static void the_digest_sees_an_arcs_turns(ctest_t *test) {
    screen(0, false);
    uint64_t quarter_turn = jui_frame_digest(&engine.frame);
    uint32_t arc = (uint32_t)(draw_of(jui_draw_arc, 0) - engine.frame.draws);
    CHECK(test, digest_with(arc, sdk_point(0, sdk_turn_whole / 2)) != quarter_turn);
    CHECK_EQ_U64(test, digest_with(arc, sdk_point(0, sdk_turn_whole / 4)), quarter_turn);
}

static void the_digest_sees_which_stroke_owns_which_points(ctest_t *test) {
    screen(0, false);
    JuiDraw stroke = *draw_of(jui_draw_stroke, 0);
    stroke.text_length = 2;
    engine.frame.draws[0] = stroke;
    engine.frame.draws[1] = stroke;
    digest_with(0, 0);
    uint64_t before = digest_with(1, 1);
    digest_with(0, 1);
    CHECK(test, digest_with(1, 0) != before);
}

static void a_layer_lifts_the_rest_of_the_paint(ctest_t *test) {
    screen(0, true);
    const JuiDraw *card = draw_of(jui_draw_rect, 0);
    CHECK(test, card != 0 && card->style == sdk_box_card && card->clip == jui_clip_layer);
    const JuiDraw *stroke = draw_of(jui_draw_stroke, 0);
    CHECK(test, stroke != 0 && (stroke->clip & jui_clip_layer) == 0);
}

static void a_slot_bound_to_a_list_reads_its_numbers(ctest_t *test) {
    screen(0, false);
    CHECK_EQ_U64(test, listed, 5);
    CHECK_EQ_U64(test, unlisted, 0);
    CHECK(test, values[0] == 12 && values[1] == -3 && values[2] == 8 && values[3] == 0);
}

static uint32_t texts_found(const char *const *expected, uint32_t count) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < engine.frame.draw_count; index++) {
        const JuiDraw *draw = &engine.frame.draws[index];
        JuiBytes text = jui_engine_draw_text(&engine, draw);
        found += draw->kind == jui_draw_text && found < count && kit_text_is(text, expected[found]) ? 1 : 0;
    }
    return found;
}

static void numbers_and_items_draw_as_text(ctest_t *test) {
    static const char *const expected[] = {"-12.34", "12.3k", "4.5M", "50%", "-2147483648", "Tue"};
    screen(0, false);
    CHECK_EQ_U64(test, texts_found(expected, 6), 6);
}

static void a_figure_is_the_number_sent_or_a_dash(ctest_t *test) {
    static const char *const expected[] = {"-", "3000000000", "-9007199254740991", "-", "-", "2.5T", "-"};
    static const char *shown[7];
    for (uint32_t index = 0; index < 7; index++) {
        shown[index] = expected[index][1] == 0 ? "\xe2\x80\x93" : expected[index];
    }
    wide = true;
    screen(0, false);
    wide = false;
    CHECK_EQ_U64(test, texts_found(shown, 7), 7);
    uint32_t row = engine.frame.row[draw_of(jui_draw_stroke, 0)->node];
    CHECK(test, jui_component_noted(&engine.tables, row, jui_note_unshown_told));
}

static void a_boxs_way_is_not_taken_for_words(ctest_t *test) {
    static const uint32_t begun[] = {0, 1, jui_text_in_place, jui_text_in_place + 4096, UINT32_MAX - 100, UINT32_MAX};
    screen(3, false);
    for (uint32_t i = 0; i < sizeof begun / sizeof begun[0]; i++) {
        JuiDraw box = {.kind = jui_draw_rect, .text_offset = begun[i], .text_length = 3U << jui_motion_style_shift | 200U};
        CHECK_EQ_U64(test, jui_engine_draw_text(&engine, &box).length, 0);
    }
}

CTEST_SUITE("engine_shapes",
            { "a_boxs_way_is_not_taken_for_words", a_boxs_way_is_not_taken_for_words },
            { "numbers_and_items_draw_as_text", numbers_and_items_draw_as_text },
            { "a_figure_is_the_number_sent_or_a_dash", a_figure_is_the_number_sent_or_a_dash },
            { "a_slot_bound_to_a_list_reads_its_numbers", a_slot_bound_to_a_list_reads_its_numbers },
            { "shapes_are_drawn_from_the_point_pool", shapes_are_drawn_from_the_point_pool },
            { "an_arc_keeps_its_centre_radii_and_turns", an_arc_keeps_its_centre_radii_and_turns },
            { "paths_past_the_pool_are_skipped", paths_past_the_pool_are_skipped },
            { "a_full_pool_refuses_points", a_full_pool_refuses_points },
            { "points_change_the_digest", points_change_the_digest },
            { "the_digest_sees_an_arcs_turns", the_digest_sees_an_arcs_turns },
            { "the_digest_sees_which_stroke_owns_which_points", the_digest_sees_which_stroke_owns_which_points },
            { "a_layer_lifts_the_rest_of_the_paint", a_layer_lifts_the_rest_of_the_paint })
