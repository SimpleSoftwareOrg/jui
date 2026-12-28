#include "ctest/ctest.h"
#include "form_inline_kit.h"

#include <string.h>

#include "core/frame/names.h"

enum {
    kind_text_field = 0,
    kind_date_time = 1,
    kind_slider = 2,
    kind_choice_picker = 3,
    slot_form_two = 2,
    slot_item_two = 15,
    slot_field_two = 25,
    slot_button_two = 32,
    slot_button_two_text = 33,
    slot_wrap = 38,
    slot_extra_item = 16,
    slot_extra_field = 26
};

static uint32_t above_height(void) {
    return sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
}

static uint32_t draw_top_of_box(ctest_t *test, uint32_t node, uint32_t want_box) {
    const JuiEngine *engine = inline_engine();
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        uint32_t box = draw->style & ((1u << sdk_variant_shift) - 1);
        if (draw->kind == jui_draw_rect && draw->node == node && box == want_box) {
            return sdk_top(draw->point);
        }
    }
    CHECK(test, false);
    return 0;
}

static uint32_t target_top(ctest_t *test, uint32_t node) {
    const JuiEngine *engine = inline_engine();
    for (uint32_t i = 0; i < engine->frame.target_count; i++) {
        if (engine->frame.targets[i].node == node) {
            return sdk_top(engine->frame.targets[i].rect.point);
        }
    }
    CHECK(test, false);
    return 0;
}

static uint32_t draw_top_of_text(ctest_t *test, const char *word, uint32_t *bottom_out) {
    const JuiEngine *engine = inline_engine();
    uint32_t length = (uint32_t)strlen(word);
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        if (draw->kind == jui_draw_text && draw->text_length == length) {
            JuiBytes bytes = jui_engine_draw_text(engine, draw);
            if (memcmp(bytes.bytes, word, bytes.length) == 0) {
                *bottom_out = sdk_top(draw->point) + sdk_height(draw->size);
                return sdk_top(draw->point);
            }
        }
    }
    CHECK(test, false);
    *bottom_out = 0;
    return 0;
}

static void add_options(void) {
    inline_write_empty_array("/opts");
    inline_write_data("/opts/0", "One");
    inline_write_data("/opts/1", "Two");
}

static uint32_t box_top_of_basic(ctest_t *test, uint32_t kind, uint32_t node) {
    if (kind == kind_slider) {
        return target_top(test, node);
    }
    if (kind == kind_choice_picker) {
        uint32_t control = sdk_token(sdk_token_control_height);
        uint32_t mark = sdk_token(sdk_token_radio_size);
        uint32_t centered = control > mark ? (control - mark) / 2 : 0;
        return draw_top_of_box(test, node, sdk_box_radio_off) - centered;
    }
    return draw_top_of_box(test, node, sdk_box_field);
}

static void add_basic_input(uint32_t field_slot, uint32_t kind, const char *label) {
    static const char *const names[] = {"bf_t", "bf_d", "bf_s", "bf_c"};
    static const char *const types[] = {"TextField", "DateTimeInput", "Slider", "ChoicePicker"};
    inline_add_basic(field_slot, names[kind], types[kind]);
    if (label != 0) {
        inline_set_text(field_slot, kind == kind_date_time ? 5 : 0, "label", label);
    }
    if (kind == kind_text_field) {
        inline_set_bound(field_slot, 1, "value", "/tf");
        inline_write_data("/tf", "");
    } else if (kind == kind_date_time) {
        inline_set_bound(field_slot, 0, "value", "/dt");
        inline_write_data("/dt", "");
    } else if (kind == kind_choice_picker) {
        add_options();
        inline_set_bound(field_slot, 2, "options", "/opts");
        inline_set_bound(field_slot, 3, "value", "/ch");
        inline_write_empty_array("/ch");
    }
}

static void add_basic_item(uint32_t index, uint32_t kind, const char *label, const char *error) {
    uint32_t item = slot_item_base + index;
    uint32_t field = slot_field_base + index;
    inline_add_form(item, "basic_item", item_kind);
    if (error != 0) {
        inline_set_text(item, 3, "error", error);
    }
    add_basic_input(field, kind, label);
    inline_set_children(item, &field, 1);
}

static void check_trio_aligned(ctest_t *test, uint32_t kind, uint32_t scale, const char *err0) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    inline_open_form(1000, 600, scale);
    inline_add_labeled_field(0, "Name", "/name", err0);
    add_basic_item(1, kind, "Own", 0);
    inline_add_button("Apply");
    inline_finish_form(kids, three_fields);
    uint32_t first = draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field);
    uint32_t second = box_top_of_basic(test, kind, inline_node_of(slot_field_base + 1));
    uint32_t button = sdk_top(engine->frame.point[inline_node_of(slot_button)]);
    CHECK_EQ_U64(test, second, first);
    CHECK_EQ_U64(test, button, first);
}

static void basic_labeled_controls_align(ctest_t *test) {
    for (uint32_t kind = 0; kind <= kind_choice_picker; kind++) {
        check_trio_aligned(test, kind, 100, 0);
        check_trio_aligned(test, kind, 100, "Required value");
        check_trio_aligned(test, kind, 200, 0);
    }
}

static void error_on_own_label_item_keeps_alignment(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    for (uint32_t kind = 0; kind <= kind_choice_picker; kind++) {
        uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
        inline_open_form(1000, 600, 100);
        inline_add_labeled_field(0, "Name", "/name", 0);
        add_basic_item(1, kind, "Own", "Invalid input");
        inline_add_button("Apply");
        inline_finish_form(kids, three_fields);
        uint32_t first = draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field);
        CHECK_EQ_U64(test, box_top_of_basic(test, kind, inline_node_of(slot_field_base + 1)), first);
        CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]), first);
    }
}

static void checkbox_and_text_are_not_shifted(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_item_base + 2};
    uint32_t chk = slot_field_base + 1;
    uint32_t txt = slot_field_base + 2;
    inline_open_form(1000, 400, 100);
    inline_add_labeled_field(0, "Name", "/name", 0);
    inline_add_form(slot_item_base + 1, "i_chk", item_kind);
    inline_add_basic(chk, "chk", "CheckBox");
    inline_set_text(chk, 0, "label", "Agree");
    inline_set_children(slot_item_base + 1, &chk, 1);
    inline_add_form(slot_item_base + 2, "i_txt", item_kind);
    inline_add_basic(txt, "txt", "Text");
    inline_set_text(txt, 0, "text", "Note");
    inline_set_children(slot_item_base + 2, &txt, 1);
    inline_finish_form(kids, three_fields);
    uint32_t box_top = draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(chk)]), box_top);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(txt)]), box_top);
}

static void check_container_child(ctest_t *test, const char *container) {
    const JuiEngine *engine = inline_engine();
    uint32_t inner = slot_field_base + 2;
    uint32_t wrap = slot_wrap;
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button, slot_item_base + 3};
    inline_open_form(360, 600, 100);
    inline_add_labeled_field(0, "Name", "/name", 0);
    inline_add_form(slot_item_base + 1, "wrapped_item", item_kind);
    inline_add_basic(wrap, "wrap", container);
    add_basic_input(inner, kind_text_field, "Inside");
    inline_set_children(wrap, &inner, 1);
    inline_set_children(slot_item_base + 1, &wrap, 1);
    inline_add_button("Go");
    inline_add_labeled_field(3, "Next", "/next", 0);
    inline_finish_form(kids, four_fields);
    uint32_t item1 = inline_node_of(slot_item_base + 1);
    uint32_t item3 = inline_node_of(slot_item_base + 3);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(wrap)]), sdk_top(engine->frame.point[item1]));
    CHECK(test, sdk_top(engine->frame.point[item3]) >= sdk_top(engine->frame.point[item1]) + sdk_height(engine->frame.size[item1]));
}

static void textfield_in_row_or_card_keeps_zero_above(ctest_t *test) {
    check_container_child(test, "Row");
    check_container_child(test, "Card");
}

static void basic_label_arriving_and_clearing_moves_line(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    inline_open_form(1000, 400, 100);
    inline_add_labeled_field(0, 0, "/name", 0);
    add_basic_item(1, kind_text_field, "", 0);
    inline_add_button("Go");
    inline_finish_form(kids, three_fields);
    uint32_t form_top = sdk_top(engine->frame.point[inline_node_of(slot_form)]);
    uint32_t form_height = sdk_height(engine->frame.size[inline_node_of(slot_form)]);
    uint32_t above = above_height();
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field), form_top);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 1), sdk_box_field), form_top);
    inline_set_text(slot_field_base + 1, 0, "label", "Name");
    jui_engine_frame(engine);
    CHECK_EQ_U64(test, sdk_height(engine->frame.size[inline_node_of(slot_form)]), form_height + above);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field), form_top + above);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 1), sdk_box_field), form_top + above);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]), form_top + above);
    inline_set_text(slot_field_base + 1, 0, "label", "");
    jui_engine_frame(engine);
    CHECK_EQ_U64(test, sdk_height(engine->frame.size[inline_node_of(slot_form)]), form_height);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field), form_top);
}

static void item_and_textfield_both_labeled_align(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    inline_open_form(1000, 400, 100);
    inline_add_labeled_field(0, "Name", "/name", 0);
    add_basic_item(1, kind_text_field, "Inner", 0);
    inline_set_text(slot_item_base + 1, 0, "label", "Outer");
    inline_add_button("Go");
    inline_finish_form(kids, three_fields);
    uint32_t outer_bottom = 0;
    uint32_t inner_bottom = 0;
    (void)draw_top_of_text(test, "Outer", &outer_bottom);
    uint32_t inner_top = draw_top_of_text(test, "Inner", &inner_bottom);
    uint32_t box0 = draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field);
    uint32_t box1 = draw_top_of_box(test, inline_node_of(slot_field_base + 1), sdk_box_field);
    CHECK(test, inner_top >= outer_bottom);
    CHECK(test, box1 >= inner_bottom);
    CHECK_EQ_U64(test, box1, box0);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]), box0);
}

static void add_row_button(uint32_t index, const char *label) {
    uint32_t button_slot = slot_row_button + index;
    uint32_t text_slot = slot_row_text + index;
    inline_add_basic(button_slot, "rbtn", "Button");
    inline_add_basic(text_slot, "rtxt", "Text");
    inline_set_text(text_slot, 0, "text", label);
    inline_set_children(button_slot, &text_slot, 1);
}

static void build_three_line_form(uint32_t scale, uint32_t *kids) {
    inline_open_form(360, 900, scale);
    inline_add_labeled_field(0, "Query", "/q", 0);
    add_row_button(0, "A");
    add_basic_item(1, kind_text_field, "Own", 0);
    add_row_button(1, "B");
    inline_add_labeled_field(2, 0, "/c", 0);
    add_row_button(2, "C");
    inline_finish_form(kids, 6);
}

static void three_wrapped_lines_360_at_100_and_200(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_row_button + 0, slot_item_base + 1, slot_row_button + 1, slot_item_base + 2, slot_row_button + 2};
    build_three_line_form(100, kids);
    uint32_t box1 = draw_top_of_box(test, inline_node_of(slot_field_base + 1), sdk_box_field);
    uint32_t box2 = draw_top_of_box(test, inline_node_of(slot_field_base + 2), sdk_box_field);
    CHECK_EQ_U64(test, box1, sdk_top(engine->frame.point[inline_node_of(slot_row_button + 1)]));
    CHECK_EQ_U64(test, box2, sdk_top(engine->frame.point[inline_node_of(slot_item_base + 2)]));
    build_three_line_form(200, kids);
    uint32_t bottom = 0;
    for (uint32_t i = 0; i < 6; i++) {
        uint32_t node = inline_node_of(kids[i]);
        CHECK(test, sdk_width(engine->frame.size[node]) <= 360);
        CHECK(test, sdk_top(engine->frame.point[node]) >= bottom);
        bottom = sdk_top(engine->frame.point[node]) + sdk_height(engine->frame.size[node]);
    }
}

static void build_plain_second_form(void) {
    uint32_t field = slot_field_two;
    uint32_t button_text = slot_button_two_text;
    uint32_t kids[] = {slot_item_two, slot_button_two};
    inline_add_form(slot_form_two, "form2", form_kind);
    inline_set_number(slot_form_two, 0, layout_inline);
    inline_add_form(slot_item_two, "i2", item_kind);
    inline_add_basic(field, "f2", "TextField");
    inline_set_bound(field, 1, "value", "/b");
    inline_write_data("/b", "");
    inline_set_children(slot_item_two, &field, 1);
    inline_add_basic(slot_button_two, "b2", "Button");
    inline_add_basic(button_text, "bt2", "Text");
    inline_set_text(button_text, 0, "text", "Go2");
    inline_set_children(slot_button_two, &button_text, 1);
    inline_set_children(slot_form_two, kids, 2);
}

static void two_inline_forms_only_first_changes(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t form1_kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    uint32_t root_kids[] = {slot_form, slot_form_two};
    inline_start_page(1000, 600, 100);
    inline_add_basic(slot_root, "root", "Column");
    inline_add_form(slot_form, "form1", form_kind);
    inline_set_number(slot_form, 0, layout_inline);
    inline_add_labeled_field(0, 0, "/a", 0);
    add_basic_item(1, kind_text_field, "Own", 0);
    inline_add_button("Go1");
    inline_set_children(slot_form, form1_kids, three_fields);
    build_plain_second_form();
    inline_set_children(slot_root, root_kids, 2);
    jui_engine_frame(inline_engine());
    uint32_t above = above_height();
    uint32_t top1 = sdk_top(engine->frame.point[inline_node_of(slot_form)]);
    uint32_t top2 = sdk_top(engine->frame.point[inline_node_of(slot_form_two)]);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 0), sdk_box_field), top1 + above);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_two), sdk_box_field), top2);
    CHECK_EQ_U64(test, sdk_height(engine->frame.size[inline_node_of(slot_form)]), sdk_height(engine->frame.size[inline_node_of(slot_form_two)]) + above);
}

int main(int argc, char **argv) {
    static const ctest_case_t cases[] = {
        {"basic_labeled_controls_align", basic_labeled_controls_align},
        {"error_on_own_label_item_keeps_alignment", error_on_own_label_item_keeps_alignment},
        {"checkbox_and_text_are_not_shifted", checkbox_and_text_are_not_shifted},
        {"textfield_in_row_or_card_keeps_zero_above", textfield_in_row_or_card_keeps_zero_above},
        {"basic_label_arriving_and_clearing_moves_line", basic_label_arriving_and_clearing_moves_line},
        {"item_and_textfield_both_labeled_align", item_and_textfield_both_labeled_align},
        {"three_wrapped_lines_360_at_100_and_200", three_wrapped_lines_360_at_100_and_200},
        {"two_inline_forms_only_first_changes", two_inline_forms_only_first_changes},
    };
    return ctest_run(argc, argv, "form_inline_basic_test", cases, sizeof cases / sizeof cases[0]);
}
