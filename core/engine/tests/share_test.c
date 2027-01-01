#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_row,
    slot_mark,
    slot_words,
    slot_inner,
    slot_button,
    slot_label,
    slot_part,
    slot_below,
    slot_outer,
    slot_probe,
    slot_shown,
    slot_lifted,
    view_width = 390,
    narrow_width = 320,
    middle_width = 300,
    view_height = 844,
    widths_from = 200,
    widths_to = 1280,
    width_step = 27,
    two = 2,
    probe_catalog = 1,
    probe_hash = 0x51a7e,
    probe_height = 20,
    own_width = 240,
    most_lines = 200,
    word_bytes = 5,
    words_bytes = 8192
};

static const char long_words[] = "After this change some alerts are no longer shown to anybody on this screen, "
                                 "and a warning that loses its last words says the opposite of what it was written for.";

static JuiEngine engine;
static uint32_t measured;
static char many_words[words_bytes];

static void probe_constrain(SdkNode node, SdkSize max) {
    if (max > 0) {
        sdk_overlay(sdk_child(node, 1), sdk_overlay_anchored);
        sdk_focus_scope(node, 1);
    }
}

static SdkSize probe_measure(SdkNode node, SdkSize max) {
    measured += node != sdk_node_none ? 1 : 0;
    return sdk_size(sdk_width(max), probe_height);
}

static void probe_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
}

static SdkSize own_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(own_width, probe_height) : 0;
}

static const SdkComponent probe_components[] = {{probe_constrain, probe_measure, probe_paint, 0, 0}, {0, own_measure, probe_paint, 0, 0}};
static const SdkPackage probe = {.abi_hash = sdk_abi_hash, .catalog_hash = probe_hash, .component_count = 2, .components = probe_components};

static void children(uint32_t slot, uint32_t first, uint32_t second) {
    uint32_t both[] = {first, second};
    kit_children(&engine, slot, both, two);
}

static void page(uint32_t width) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, view_height);
    kit_component(&engine, slot_root, "root", "Column");
    children(slot_root, slot_row, slot_below);
    kit_component(&engine, slot_row, "row", "Row");
    kit_component(&engine, slot_below, "below", "Text");
    kit_text(&engine, slot_below, "text", "Below");
    kit_component(&engine, slot_mark, "mark", "Icon");
    kit_text(&engine, slot_mark, "name", "warning");
    kit_component(&engine, slot_words, "words", "Text");
    kit_text(&engine, slot_words, "text", long_words);
}

static SdkSize size_of(uint32_t slot) {
    return engine.frame.size[kit_node_of(&engine, slot)];
}

static uint32_t right_of(uint32_t slot) {
    return sdk_left(engine.frame.point[kit_node_of(&engine, slot)]) + sdk_width(size_of(slot));
}

static uint32_t top_of(uint32_t slot) {
    return sdk_top(engine.frame.point[kit_node_of(&engine, slot)]);
}

static uint32_t words_height(void) {
    JuiBytes text = {(const uint8_t *)long_words, sizeof long_words - 1};
    return sdk_height(jui_host_text_size(text, sdk_style_body, sdk_width(size_of(slot_words))));
}

static void check_whole(ctest_t *test, uint32_t width) {
    CHECK(test, sdk_height(size_of(slot_words)) >= words_height());
    CHECK(test, right_of(slot_words) <= width);
    CHECK(test, sdk_height(size_of(slot_row)) >= sdk_height(size_of(slot_words)));
    CHECK(test, top_of(slot_below) >= top_of(slot_words) + words_height());
}

static void a_text_with_a_weight_gets_its_lines(ctest_t *test) {
    for (uint32_t width = widths_from; width <= widths_to; width += width_step) {
        page(width);
        children(slot_row, slot_mark, slot_words);
        kit_number(&engine, slot_words, "weight", 1);
        jui_engine_frame(&engine);
        check_whole(test, width);
    }
}

static void a_text_without_a_weight_takes_the_rest(ctest_t *test) {
    for (uint32_t width = widths_from; width <= widths_to; width += width_step) {
        page(width);
        children(slot_row, slot_mark, slot_words);
        jui_engine_frame(&engine);
        check_whole(test, width);
    }
}

static void nested(uint32_t width) {
    page(width);
    children(slot_row, slot_mark, slot_part);
    kit_component(&engine, slot_part, "part", "Card");
    kit_number(&engine, slot_part, "weight", 1);
    kit_child_at(&engine, slot_part, "child", slot_inner);
    kit_component(&engine, slot_inner, "inner", "Row");
    children(slot_inner, slot_mark, slot_words);
    kit_number(&engine, slot_words, "weight", 1);
    jui_engine_frame(&engine);
}

static void a_text_deep_in_a_part_gets_its_lines(ctest_t *test) {
    for (uint32_t width = widths_from; width <= widths_to; width += width_step) {
        nested(width);
        check_whole(test, width - sdk_token(sdk_token_card_padding));
    }
}

static void button(void) {
    kit_component(&engine, slot_button, "start", "Button");
    kit_child_at(&engine, slot_button, "child", slot_label);
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Start the whole issue");
}

static void a_button_keeps_its_width_beside_a_long_text(ctest_t *test) {
    static const uint32_t alone[] = {slot_button};
    page(view_width);
    button();
    kit_children(&engine, slot_row, alone, 1);
    jui_engine_frame(&engine);
    uint32_t before = sdk_width(size_of(slot_button));
    children(slot_row, slot_words, slot_button);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_button)), before);
    check_whole(test, view_width);
}

static void the_lines_follow_the_window(ctest_t *test) {
    page(narrow_width);
    children(slot_row, slot_mark, slot_words);
    kit_number(&engine, slot_words, "weight", 1);
    jui_engine_frame(&engine);
    uint32_t narrow = sdk_height(size_of(slot_words));
    kit_viewport(&engine, widths_to, view_height);
    jui_engine_frame(&engine);
    CHECK(test, sdk_height(size_of(slot_words)) < narrow);
    kit_viewport(&engine, narrow_width, view_height);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_height(size_of(slot_words)), narrow);
}

static uint32_t painted_height(void) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = kit_node_of(&engine, slot_words);
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        if (frame->draws[i].kind == jui_draw_text && frame->draws[i].point == frame->point[node]) {
            return sdk_height(frame->draws[i].size);
        }
    }
    return 0;
}

static uint32_t lines_of(uint32_t words, ctest_t *test) {
    memcpy(many_words + (words - 1) * word_bytes, "aaaa ", word_bytes + 1);
    kit_text(&engine, slot_words, "text", many_words);
    jui_engine_frame(&engine);
    JuiBytes text = {(const uint8_t *)many_words, words * word_bytes};
    uint32_t height = sdk_height(size_of(slot_words));
    CHECK_EQ_U64(test, height, sdk_height(jui_host_text_size(text, sdk_style_body, sdk_width(size_of(slot_words)))));
    CHECK_EQ_U64(test, painted_height(), height);
    return height / sdk_token(sdk_token_line_height_body);
}

static void every_number_of_lines_is_the_one_painted(ctest_t *test) {
    static const uint32_t widths[] = {widths_from, middle_width};
    for (uint32_t i = 0; i < two; i++) {
        page(widths[i]);
        children(slot_row, slot_mark, slot_words);
        kit_number(&engine, slot_words, "weight", 1);
        kit_text(&engine, slot_row, "align", "start");
        uint32_t reached = 0;
        for (uint32_t words = 1; reached < most_lines && words * word_bytes < words_bytes; words++) {
            uint32_t lines = lines_of(words, test);
            CHECK(test, lines <= reached + 1);
            reached = lines;
        }
        CHECK_EQ_U64(test, reached, most_lines);
    }
}

static void row(uint32_t slot, const char *name, uint32_t part) {
    kit_component(&engine, slot, name, "Row");
    children(slot, slot_mark, part);
    kit_number(&engine, slot, "weight", 1);
}

static void probe_in_three_rows(void) {
    page(view_width);
    kit_catalog(&engine, probe_catalog, "https://example.org/probe.json", probe_hash);
    (void)jui_engine_register(&engine, &probe);
    row(slot_row, "row", slot_outer);
    row(slot_outer, "outer", slot_inner);
    row(slot_inner, "inner", slot_probe);
    kit_typed(&engine, slot_probe, probe_catalog, 0);
    kit_number(&engine, slot_probe, "weight", 1);
    children(slot_probe, slot_shown, slot_lifted);
    kit_component(&engine, slot_shown, "shown", "Text");
    kit_text(&engine, slot_shown, "text", "Shown");
    kit_component(&engine, slot_lifted, "lifted", "Text");
    kit_text(&engine, slot_lifted, "text", "Lifted");
}

static void a_part_in_three_rows_is_measured_twice(ctest_t *test) {
    probe_in_three_rows();
    uint32_t builds = engine.builds;
    measured = 0;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, measured, two * (engine.builds - builds));
    CHECK(test, right_of(slot_probe) <= view_width);
    CHECK_EQ_U64(test, sdk_width(engine.frame.max[kit_node_of(&engine, slot_probe)]), sdk_width(size_of(slot_probe)));
}

static void a_part_measured_again_is_registered_once(ctest_t *test) {
    probe_in_three_rows();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.scope_mark_count, 1);
    CHECK_EQ_U64(test, engine.frame.overlay_count, 1);
    CHECK_EQ_U64(test, engine.frame.max[kit_node_of(&engine, slot_lifted)], engine.viewport);
}

static void a_part_with_its_own_width_keeps_it(ctest_t *test) {
    page(narrow_width);
    kit_catalog(&engine, probe_catalog, "https://example.org/probe.json", probe_hash);
    (void)jui_engine_register(&engine, &probe);
    button();
    kit_typed(&engine, slot_probe, probe_catalog, 1);
    children(slot_row, slot_probe, slot_button);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_width(size_of(slot_probe)), own_width);
    CHECK(test, top_of(slot_button) >= top_of(slot_probe) + probe_height);
    CHECK_EQ_U64(test, engine.frame.scroll_count, 0);
}

CTEST_SUITE("share",
            {"a_part_with_its_own_width_keeps_it", a_part_with_its_own_width_keeps_it},
            {"every_number_of_lines_is_the_one_painted", every_number_of_lines_is_the_one_painted},
            {"a_part_in_three_rows_is_measured_twice", a_part_in_three_rows_is_measured_twice},
            {"a_part_measured_again_is_registered_once", a_part_measured_again_is_registered_once},
            {"a_text_with_a_weight_gets_its_lines", a_text_with_a_weight_gets_its_lines},
            {"a_text_without_a_weight_takes_the_rest", a_text_without_a_weight_takes_the_rest},
            {"a_text_deep_in_a_part_gets_its_lines", a_text_deep_in_a_part_gets_its_lines},
            {"a_button_keeps_its_width_beside_a_long_text", a_button_keeps_its_width_beside_a_long_text},
            {"the_lines_follow_the_window", the_lines_follow_the_window})
