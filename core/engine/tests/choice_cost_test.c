#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "core/frame/frame.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_choice,
    small_count = 50,
    large_count = 100,
    view_width = 360,
    view_height = 6000,
    label_cap = 16,
    program_cap = 8192,
    halves = 2,
    chip_target = 10,
    check_target = 3,
    filter_target = 3,
    filter_cap = 32,
    wide_bytes = 128,
    key_tab = records_key_named_base + records_named_tab
};

static JuiEngine engine;
static RecordsProgramWriter writer;
static uint8_t program[program_cap];

typedef struct {
    uint32_t count;
    const char *display;
    uint32_t filterable;
    const char *prefix;
    uint32_t alternate;
} ChoiceSpec;

static void send_options(uint32_t count, const char *prefix, uint32_t alternate) {
    char label[label_cap];
    records_program_reset(&writer);
    for (uint32_t i = 0; i < count; i++) {
        const char *tag = alternate != 0 && i % halves != 0 ? "zz" : prefix;
        int len = snprintf(label, sizeof label, "%s%02u", tag, i);
        records_program_text(&writer, records_op_string, (const uint8_t *)label, (uint32_t)len);
    }
    records_program_emit(&writer, records_op_list, count, 0);
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    kit_program(&engine, slot_choice, "options", bytes);
}

static void setup_choice(const ChoiceSpec *spec) {
    static const uint32_t children[] = {slot_choice};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_choice, "choice", "ChoicePicker");
    kit_text(&engine, slot_choice, "label", "Pick");
    kit_text(&engine, slot_choice, "variant", "multipleSelection");
    kit_text(&engine, slot_choice, "displayStyle", spec->display);
    kit_bound(&engine, slot_choice, "value", "/picked");
    kit_data_container(&engine, "/picked", records_value_array);
    if (spec->filterable != 0) {
        kit_number(&engine, slot_choice, "filterable", 1);
    }
    send_options(spec->count, spec->prefix, spec->alternate);
    jui_engine_frame(&engine);
    if (spec->filterable != 0) {
        kit_key(&engine, key_tab, 0);
        kit_type(&engine, "a");
        jui_engine_frame(&engine);
    }
}

static uint32_t frame_evals(void) {
    uint32_t before = engine.frame.text_evals;
    jui_engine_frame(&engine);
    return engine.frame.text_evals - before;
}

static uint32_t press_evals(void) {
    uint32_t node = kit_node_of(&engine, slot_choice);
    uint32_t left = sdk_left(engine.frame.point[node]) + sdk_width(engine.frame.size[node]) - 1;
    uint32_t top = sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) - 1;
    uint32_t before = engine.frame.text_evals;
    kit_pointer(&engine, records_pointer_down, left, top);
    uint32_t after = engine.frame.text_evals;
    kit_pointer(&engine, records_pointer_up, left, top);
    return after - before;
}

static uint32_t picked_node(void) {
    return jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), (JuiBytes){(const uint8_t *)"picked", 6});
}

static uint32_t chosen_count(void) {
    return jui_data_count(&engine.data, picked_node());
}

static int chosen_is(uint32_t index, const char *expected) {
    uint32_t item = jui_data_item(&engine.data, picked_node(), index);
    return kit_text_is(jui_data_text(&engine.data, item), expected);
}

static uint32_t rect_index(uint32_t ordinal) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind != jui_draw_rect) {
            continue;
        }
        if (seen == ordinal) {
            return i;
        }
        seen++;
    }
    return engine.frame.draw_count;
}

static void click_rect(ctest_t *test, uint32_t ordinal) {
    uint32_t draw = rect_index(ordinal);
    CHECK(test, draw < engine.frame.draw_count);
    if (draw >= engine.frame.draw_count) {
        return;
    }
    SdkPoint point = engine.frame.draws[draw].point;
    SdkSize size = engine.frame.draws[draw].size;
    kit_click(&engine, sdk_left(point) + sdk_width(size) / halves, sdk_top(point) + sdk_height(size) / halves);
}

static void check_linear(ctest_t *test, uint32_t small_cost, uint32_t large_cost) {
    CHECK(test, small_cost > 0);
    CHECK(test, large_cost <= small_cost * halves + 20);
}

static void chips_paint_and_press_scale_linearly(ctest_t *test) {
    ChoiceSpec small = {small_count, "chips", 0, "opt", 0};
    setup_choice(&small);
    uint32_t small_paint = frame_evals();
    uint32_t small_press = press_evals();

    ChoiceSpec large = {large_count, "chips", 0, "opt", 0};
    setup_choice(&large);
    uint32_t large_paint = frame_evals();
    uint32_t large_press = press_evals();

    check_linear(test, small_paint, large_paint);
    check_linear(test, small_press, large_press);
}

static void filtered_paint_and_press_scale_linearly(ctest_t *test) {
    ChoiceSpec small = {small_count, "chips", 1, "ab", 0};
    setup_choice(&small);
    uint32_t small_paint = frame_evals();
    uint32_t small_press = press_evals();

    ChoiceSpec large = {large_count, "chips", 1, "ab", 0};
    setup_choice(&large);
    uint32_t large_paint = frame_evals();
    uint32_t large_press = press_evals();

    check_linear(test, small_paint, large_paint);
    check_linear(test, small_press, large_press);
}

static void checkboxes_paint_and_press_scale_linearly(ctest_t *test) {
    ChoiceSpec small = {small_count, "checkbox", 0, "opt", 0};
    setup_choice(&small);
    uint32_t small_paint = frame_evals();
    uint32_t small_press = press_evals();

    ChoiceSpec large = {large_count, "checkbox", 0, "opt", 0};
    setup_choice(&large);
    uint32_t large_paint = frame_evals();
    uint32_t large_press = press_evals();

    check_linear(test, small_paint, large_paint);
    check_linear(test, small_press, large_press);
}

static void clicks_hit_the_right_options(ctest_t *test) {
    ChoiceSpec chips_spec = {small_count, "chips", 0, "opt", 0};
    setup_choice(&chips_spec);
    click_rect(test, 0);
    CHECK_EQ_U64(test, chosen_count(), 1);
    CHECK(test, chosen_is(0, "opt00"));
    click_rect(test, chip_target);
    CHECK_EQ_U64(test, chosen_count(), 2);
    CHECK(test, chosen_is(1, "opt10"));
    kit_click(&engine, view_width - 1, view_height - 1);
    CHECK_EQ_U64(test, chosen_count(), 2);

    ChoiceSpec check_spec = {small_count, "checkbox", 0, "opt", 0};
    setup_choice(&check_spec);
    click_rect(test, check_target);
    CHECK_EQ_U64(test, chosen_count(), 1);
    CHECK(test, chosen_is(0, "opt03"));
    kit_click(&engine, view_width - 1, view_height - 1);
    CHECK_EQ_U64(test, chosen_count(), 1);

    ChoiceSpec filter_spec = {small_count, "chips", 1, "ab", 1};
    setup_choice(&filter_spec);
    click_rect(test, filter_target + 1);
    CHECK_EQ_U64(test, chosen_count(), 1);
    CHECK(test, chosen_is(0, "ab04"));
}

static void the_letter_of_space_stays_out_of_the_filter(ctest_t *test) {
    ChoiceSpec spec = {small_count, "chips", 1, "ab", 1};
    setup_choice(&spec);
    kit_key(&engine, records_key_named_base + records_named_arrow_down, 0);
    kit_key(&engine, ' ', 0);
    kit_type(&engine, " ");
    CHECK_EQ_U64(test, chosen_count(), 1);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].length, 1);
}

static void enter_with_no_option_left_chooses_nothing(ctest_t *test) {
    ChoiceSpec spec = {small_count, "chips", 1, "ab", 1};
    setup_choice(&spec);
    kit_type(&engine, "q");
    jui_engine_frame(&engine);
    kit_key(&engine, records_key_named_base + records_named_enter, 0);
    CHECK_EQ_U64(test, chosen_count(), 0);
}

static void a_press_beside_the_options_leaves_the_filter(ctest_t *test) {
    ChoiceSpec spec = {small_count, "chips", 1, "ab", 1};
    setup_choice(&spec);
    CHECK(test, engine.frame.editor_node != jui_row_none);
    kit_click(&engine, view_width - 1, view_height - 1);
    jui_engine_frame(&engine);
    CHECK(test, !jui_frame_editor_at(&engine, kit_node_of(&engine, slot_choice)));
    CHECK_EQ_U64(test, chosen_count(), 0);
}

static void filter_holds_thirty_two_characters(ctest_t *test) {
    ChoiceSpec spec = {small_count, "chips", 1, "ab", 1};
    setup_choice(&spec);
    kit_type(&engine, "bcdefghijklmnopqrstuvwxyzabcdefg");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].length, filter_cap);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].bytes[filter_cap - 1], 'f');
    kit_key(&engine, records_key_named_base + records_named_backspace, 0);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].length, filter_cap - 1);
}

static void filter_holds_thirty_two_wide_characters(ctest_t *test) {
    ChoiceSpec spec = {small_count, "chips", 1, "ab", 1};
    setup_choice(&spec);
    kit_key(&engine, records_key_named_base + records_named_backspace, 0);
    for (uint32_t i = 0; i < filter_cap + 1; i++) {
        kit_type(&engine, "\xF0\x9F\x98\x80");
    }
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.local_texts.texts[0].length, wide_bytes);
}

CTEST_SUITE("choice_cost",
            { "filter_holds_thirty_two_characters", filter_holds_thirty_two_characters },
            { "filter_holds_thirty_two_wide_characters", filter_holds_thirty_two_wide_characters },
            { "enter_with_no_option_left_chooses_nothing", enter_with_no_option_left_chooses_nothing },
            { "a_press_beside_the_options_leaves_the_filter", a_press_beside_the_options_leaves_the_filter },
            { "the_letter_of_space_stays_out_of_the_filter", the_letter_of_space_stays_out_of_the_filter },
            { "chips_paint_and_press_scale_linearly", chips_paint_and_press_scale_linearly },
            { "filtered_paint_and_press_scale_linearly", filtered_paint_and_press_scale_linearly },
            { "checkboxes_paint_and_press_scale_linearly", checkboxes_paint_and_press_scale_linearly },
            { "clicks_hit_the_right_options", clicks_hit_the_right_options })
