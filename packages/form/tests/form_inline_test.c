#include "ctest/ctest.h"
#include "form_inline_kit.h"

#include <string.h>

#include "core/frame/names.h"

static void inline_check_item_at(ctest_t *test, uint32_t index, uint32_t left, uint32_t top) {
    const JuiEngine *engine = inline_engine();
    uint32_t item = inline_node_of(slot_item_base + index);
    CHECK_EQ_U64(test, sdk_left(engine->frame.point[item]), left);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[item]), top);
    CHECK_EQ_U64(test, sdk_width(engine->frame.size[item]), field_width);
}

static void wide_form_puts_all_on_one_line(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    inline_build_fields_form((FormCase){1000, 100, three_fields, "Apply", 0, 0});
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t above = sdk_token(sdk_token_line_height_caption) + gap;
    uint32_t form = inline_node_of(slot_form);
    uint32_t button = inline_node_of(slot_button);
    uint32_t form_left = sdk_left(engine->frame.point[form]);
    uint32_t form_top = sdk_top(engine->frame.point[form]);
    for (uint32_t i = 0; i < three_fields; i++) {
        inline_check_item_at(test, i, form_left + (field_width + gap) * i, form_top);
        CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_field_base + i)]), form_top + above);
    }
    CHECK_EQ_U64(test, sdk_left(engine->frame.point[button]), form_left + (field_width + gap) * three_fields);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[button]), form_top + above);
    CHECK(test, sdk_width(engine->frame.size[button]) > 0);
    CHECK(test, sdk_width(engine->frame.size[button]) < field_width);
    CHECK(test, sdk_left(engine->frame.point[button]) + sdk_width(engine->frame.size[button]) <= form_left + 1000);
}

static void narrow_form_wraps_lines(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    inline_build_fields_form((FormCase){360, 100, three_fields, "Apply", 0, 0});
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t above = sdk_token(sdk_token_line_height_caption) + gap;
    uint32_t form = inline_node_of(slot_form);
    uint32_t button = inline_node_of(slot_button);
    uint32_t form_left = sdk_left(engine->frame.point[form]);
    uint32_t form_top = sdk_top(engine->frame.point[form]);
    uint32_t row_height = sdk_height(engine->frame.size[inline_node_of(slot_item_base)]);
    for (uint32_t i = 0; i < three_fields; i++) {
        inline_check_item_at(test, i, form_left, form_top + row_height * i);
    }
    CHECK_EQ_U64(test, sdk_left(engine->frame.point[button]), form_left + field_width + gap);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[button]), form_top + row_height * 2 + above);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[button]), sdk_top(engine->frame.point[inline_node_of(slot_field_base + 2)]));
    CHECK(test, sdk_left(engine->frame.point[button]) + sdk_width(engine->frame.size[button]) <= form_left + 360);
}

static void error_in_any_place_grows_its_line(ctest_t *test) {
    const char *long_error = "This value is far too long to fit inside one line of the inline form field so it must wrap";
    JuiEngine *engine = inline_engine();
    for (uint32_t wrong = 0; wrong < 2; wrong++) {
        inline_build_fields_form((FormCase){600, 100, four_fields, 0, long_error, wrong});
        uint32_t item = inline_node_of(slot_item_base + wrong);
        uint32_t next = inline_node_of(slot_item_base + 2);
        CHECK(test, sdk_top(engine->frame.point[next]) >= sdk_top(engine->frame.point[item]) + sdk_height(engine->frame.size[item]));
    }
}

static void error_grows_line_without_overlap(ctest_t *test) {
    const char *long_error = "This value is far too long to fit inside one line of the inline form field so it must wrap";
    JuiEngine *engine = inline_engine();
    inline_build_fields_form((FormCase){600, 100, four_fields, 0, 0, 0});
    uint32_t plain_item1 = inline_node_of(slot_item_base + 1);
    uint32_t plain_left1 = sdk_left(engine->frame.point[plain_item1]);
    uint32_t plain_top2 = sdk_top(engine->frame.point[inline_node_of(slot_item_base + 2)]);
    uint32_t plain_height1 = sdk_height(engine->frame.size[plain_item1]);
    inline_build_fields_form((FormCase){600, 100, four_fields, 0, long_error, 1});
    uint32_t item0 = inline_node_of(slot_item_base + 0);
    uint32_t item1 = inline_node_of(slot_item_base + 1);
    uint32_t item2 = inline_node_of(slot_item_base + 2);
    uint32_t item3 = inline_node_of(slot_item_base + 3);
    uint32_t error_bottom = sdk_top(engine->frame.point[item1]) + sdk_height(engine->frame.size[item1]);
    CHECK(test, sdk_height(engine->frame.size[item1]) > plain_height1);
    CHECK_EQ_U64(test, sdk_left(engine->frame.point[item1]), plain_left1);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[item1]), sdk_top(engine->frame.point[item0]));
    CHECK(test, sdk_top(engine->frame.point[item2]) > plain_top2);
    CHECK(test, sdk_top(engine->frame.point[item2]) >= error_bottom);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[item3]), sdk_top(engine->frame.point[item2]));
    CHECK_EQ_U64(test, sdk_left(engine->frame.point[item3]), plain_left1);
}

static void large_text_at_narrow_width_fills_form(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    inline_build_fields_form((FormCase){360, 200, three_fields, "Go", 0, 0});
    uint32_t form_left = sdk_left(engine->frame.point[inline_node_of(slot_form)]);
    uint32_t prev_bottom = sdk_top(engine->frame.point[inline_node_of(slot_form)]);
    for (uint32_t i = 0; i < three_fields; i++) {
        uint32_t item = inline_node_of(slot_item_base + i);
        uint32_t field = inline_node_of(slot_field_base + i);
        CHECK_EQ_U64(test, sdk_width(engine->frame.size[item]), 360);
        CHECK_EQ_U64(test, sdk_width(engine->frame.size[field]), 360);
        CHECK_EQ_U64(test, sdk_left(engine->frame.point[item]), form_left);
        CHECK(test, sdk_top(engine->frame.point[item]) >= prev_bottom);
        prev_bottom = sdk_top(engine->frame.point[item]) + sdk_height(engine->frame.size[item]);
    }
    uint32_t button = inline_node_of(slot_button);
    CHECK_EQ_U64(test, sdk_left(engine->frame.point[button]), form_left);
    CHECK(test, sdk_top(engine->frame.point[button]) >= prev_bottom);
}

static void add_text_item(uint32_t index, const char *label, const char *text) {
    static const char *const item_names[] = {"i0", "i1", "i2"};
    static const char *const text_names[] = {"t0", "t1", "t2"};
    uint32_t item = slot_item_base + index;
    uint32_t child = slot_field_base + index;
    inline_add_form(item, item_names[index], item_kind);
    inline_set_text(item, 0, "label", label);
    inline_add_basic(child, text_names[index], "Text");
    inline_set_text(child, 0, "text", text);
    inline_set_children(item, &child, 1);
}

static bool draw_has_ellipsis(const JuiDraw *draw) {
    JuiBytes text = jui_engine_draw_text(inline_engine(), draw);
    for (uint32_t i = 0; i + 2 < text.length; i++) {
        if (text.bytes[i] == 0xE2 && text.bytes[i + 1] == 0x80 && text.bytes[i + 2] == 0xA6) {
            return true;
        }
    }
    return false;
}

static void small_control_is_as_wide_as_its_label(ctest_t *test) {
    const char *const labels[] = {"Include the entries of last year", "Include the archived entries of last year and of the year before"};
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_item_base + 2};
    inline_open_form(1000, 400, 100);
    add_text_item(0, labels[0], "Hi");
    add_text_item(1, labels[1], "Ok");
    add_text_item(2, labels[0], "Yes");
    inline_set_number(kids[2], 1, 1);
    inline_finish_form(kids, 3);
    uint32_t whole = 0;
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        whole += draw->kind == jui_draw_text && draw->text_length == (uint32_t)strlen(labels[0]) && !draw_has_ellipsis(draw);
    }
    uint32_t first = sdk_width(engine->frame.size[inline_node_of(kids[0])]);
    CHECK_EQ_U64(test, whole, 2);
    CHECK(test, first > inline_base_min && first < field_width);
    CHECK_EQ_U64(test, sdk_width(engine->frame.size[inline_node_of(kids[1])]), field_width);
}

static void short_items_take_minimum_scaled_width(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1};
    inline_open_form(600, 400, 200);
    add_text_item(0, "A", "Hi");
    add_text_item(1, "B", "Ok");
    inline_finish_form(kids, 2);
    uint32_t font = sdk_token(sdk_token_font_size_body);
    uint32_t least = inline_base_min * (font > base_font ? font : base_font) / base_font;
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t item0 = inline_node_of(kids[0]);
    uint32_t item1 = inline_node_of(kids[1]);
    CHECK_EQ_U64(test, sdk_width(engine->frame.size[item0]), least);
    CHECK_EQ_U64(test, sdk_width(engine->frame.size[item1]), least);
    CHECK_EQ_U64(test, sdk_left(engine->frame.point[item1]), sdk_left(engine->frame.point[item0]) + least + gap);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[item1]), sdk_top(engine->frame.point[item0]));
}

static void tab_follows_reading_order(ctest_t *test) {
    static const uint32_t order[] = {
        slot_field_base + 0,
        slot_field_base + 1,
        slot_field_base + 2,
        slot_button
    };
    JuiEngine *engine = inline_engine();
    inline_build_fields_form((FormCase){600, 100, three_fields, "Apply", 0, 0});
    for (uint32_t i = 0; i < four_fields; i++) {
        inline_send_key(records_named_tab);
        CHECK_EQ_U64(test, engine->focus.row, inline_row_of(order[i]));
    }
}

static void alone_wider_than_form_clamps_to_form(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    uint32_t button_slot = slot_button;
    const char *long_text = "This button label is much wider than the narrow inline form container itself";
    inline_open_form(300, 400, 100);
    inline_add_button(long_text);
    inline_finish_form(&button_slot, 1);
    uint32_t button = inline_node_of(button_slot);
    uint32_t width = sdk_width(engine->frame.size[button]);
    CHECK(test, width > 0);
    CHECK(test, width <= 300);
    CHECK(test, sdk_height(engine->frame.size[button]) > sdk_token(sdk_token_control_height));
}

static void five_fields_last_not_stretched(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    inline_build_fields_form((FormCase){1000, 100, five_fields, 0, 0, 0});
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t form = inline_node_of(slot_form);
    uint32_t form_left = sdk_left(engine->frame.point[form]);
    uint32_t form_top = sdk_top(engine->frame.point[form]);
    uint32_t row_height = sdk_height(engine->frame.size[inline_node_of(slot_item_base)]);
    for (uint32_t i = 0; i < four_fields; i++) {
        inline_check_item_at(test, i, form_left + (field_width + gap) * i, form_top);
    }
    inline_check_item_at(test, four_fields, form_left, form_top + row_height);
}

static void three_fields_wrap_for_gaps(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    inline_build_fields_form((FormCase){730, 100, three_fields, 0, 0, 0});
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t form = inline_node_of(slot_form);
    uint32_t form_left = sdk_left(engine->frame.point[form]);
    uint32_t form_top = sdk_top(engine->frame.point[form]);
    uint32_t row_height = sdk_height(engine->frame.size[inline_node_of(slot_item_base)]);
    inline_check_item_at(test, 0, form_left, form_top);
    inline_check_item_at(test, 1, form_left + field_width + gap, form_top);
    inline_check_item_at(test, 2, form_left, form_top + row_height);
}

static void unlabeled_item_aligns_with_fields(ctest_t *test) {
    const char *long_error = "This error message is long enough to wrap onto multiple lines beneath the unlabeled field";
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_item_base + 2};
    inline_open_form(600, 500, 100);
    inline_add_labeled_field(0, "Query", "/q", 0);
    inline_add_labeled_field(1, 0, "/s", long_error);
    inline_add_labeled_field(2, "City", "/c", 0);
    inline_finish_form(kids, three_fields);
    uint32_t above = sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
    uint32_t form_top = sdk_top(engine->frame.point[inline_node_of(slot_form)]);
    uint32_t item1 = inline_node_of(slot_item_base + 1);
    uint32_t item2 = inline_node_of(slot_item_base + 2);
    uint32_t item1_bottom = sdk_top(engine->frame.point[item1]) + sdk_height(engine->frame.size[item1]);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[item1]), form_top + above);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_field_base + 1)]), sdk_top(engine->frame.point[inline_node_of(slot_field_base + 0)]));
    CHECK(test, sdk_top(engine->frame.point[item2]) >= item1_bottom);
}

static uint32_t check_node_text_bottom(ctest_t *test, uint32_t node, uint32_t bottom) {
    const JuiEngine *engine = inline_engine();
    uint32_t draws = 0;
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == node) {
            draws++;
            CHECK(test, sdk_top(draw->point) + sdk_height(draw->size) <= bottom);
        }
    }
    return draws;
}

static void long_text_field_does_not_overlap(ctest_t *test) {
    const char *long_value = "alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho";
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_button};
    inline_open_form(180, 500, 100);
    inline_add_labeled_field(0, "Notes", "/notes", 0);
    inline_set_text(slot_field_base + 0, 1, "variant", "longText");
    inline_write_data("/notes", long_value);
    inline_add_button("Save");
    inline_finish_form(kids, 2);
    uint32_t field = inline_node_of(slot_field_base + 0);
    uint32_t field_bottom = sdk_top(engine->frame.point[field]) + sdk_height(engine->frame.size[field]);
    CHECK(test, check_node_text_bottom(test, field, field_bottom) > 0);
    CHECK(test, sdk_height(engine->frame.size[field]) > sdk_token(sdk_token_control_height));
    CHECK(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]) >= field_bottom);
}

static void add_buttons(uint32_t row_slot, const char *type, uint32_t *buttons) {
    static const char *const button_names[] = {"b0", "b1", "b2"};
    static const char *const text_names[] = {"bt0", "bt1", "bt2"};
    static const char *const labels[] = {"First action", "Second action", "Third action"};
    inline_add_basic(row_slot, "actions", type);
    for (uint32_t i = 0; i < row_button_count; i++) {
        uint32_t btn = slot_row_button + i;
        uint32_t txt = slot_row_text + i;
        inline_add_basic(btn, button_names[i], "Button");
        inline_add_basic(txt, text_names[i], "Text");
        inline_set_text(txt, 0, "text", labels[i]);
        inline_set_children(btn, &txt, 1);
        buttons[i] = btn;
    }
    inline_set_children(row_slot, buttons, row_button_count);
}

static void row_of_buttons_wraps_in_narrow_form(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    uint32_t row_slot = slot_row;
    uint32_t buttons[row_button_count];
    inline_open_form(320, 400, 100);
    add_buttons(row_slot, "Row", buttons);
    inline_finish_form(&row_slot, 1);
    uint32_t first = inline_node_of(buttons[0]);
    uint32_t third = inline_node_of(buttons[2]);
    uint32_t form_right = sdk_left(engine->frame.point[inline_node_of(slot_form)]) + 320;
    CHECK(test, sdk_top(engine->frame.point[third]) >= sdk_top(engine->frame.point[first]) + sdk_height(engine->frame.size[first]));
    CHECK(test, sdk_left(engine->frame.point[third]) + sdk_width(engine->frame.size[third]) <= form_right);
}

static void add_select_item(uint32_t item_slot, uint32_t select_slot, const char *label) {
    uint32_t option_slot = slot_option;
    inline_add_form(item_slot, "item0", item_kind);
    inline_set_text(item_slot, 0, "label", "Choice");
    inline_add_form(select_slot, "sel", select_kind);
    inline_set_bound(select_slot, 1, "value", "/choice");
    inline_add_form(option_slot, "opt", option_kind);
    inline_set_text(option_slot, 0, "label", label);
    inline_set_text(option_slot, 1, "value", "long");
    inline_set_children(select_slot, &option_slot, 1);
    inline_set_children(item_slot, &select_slot, 1);
    inline_write_empty_array("/choice");
    inline_write_data("/choice/0", "long");
}

static void select_long_choice_does_not_overflow(ctest_t *test) {
    const char *long_choice = "A very long option label that exceeds the width of the select field by quite a lot";
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1};
    uint32_t select_slot = slot_field_base + 0;
    inline_open_form(700, 400, 100);
    add_select_item(kids[0], select_slot, long_choice);
    inline_add_labeled_field(1, "Next", "/next", 0);
    inline_finish_form(kids, 2);
    uint32_t select = inline_node_of(select_slot);
    uint32_t select_right = sdk_left(engine->frame.point[select]) + sdk_width(engine->frame.size[select]);
    uint32_t text_draws = 0;
    CHECK_EQ_U64(test, sdk_width(engine->frame.size[select]), field_width);
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == select) {
            text_draws++;
            CHECK(test, draw->text_length > 0 && draw->text_length < (uint32_t)strlen(long_choice));
            CHECK(test, sdk_left(draw->point) + sdk_width(draw->size) <= select_right);
        }
    }
    CHECK(test, text_draws > 0);
    CHECK(test, select_right <= sdk_left(engine->frame.point[inline_node_of(kids[1])]));
}

static void check_select_beside_a_field(ctest_t *test, const char *choice, bool whole) {
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 1, slot_item_base + 0};
    inline_open_form(700, 400, 100);
    inline_add_labeled_field(1, "Name", "/name", 0);
    add_select_item(kids[1], slot_field_base, choice);
    inline_finish_form(kids, 2);
    uint32_t select = inline_node_of(slot_field_base);
    uint32_t left = sdk_left(engine->frame.point[select]);
    uint32_t words = 0;
    CHECK(test, left > field_width);
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        if (draw->kind == jui_draw_text && sdk_left(draw->point) > left && sdk_top(draw->point) > sdk_top(engine->frame.point[select])) {
            words++;
            CHECK(test, draw->text_length > 0 && (draw->text_length == (uint32_t)strlen(choice)) == whole);
            uint32_t arrow = left + field_width - sdk_token(sdk_token_icon_size) - sdk_token(sdk_token_control_padding);
            CHECK(test, sdk_left(draw->point) + sdk_width(draw->size) <= arrow);
        }
    }
    CHECK_EQ_U64(test, words, 1);
}

static void select_beside_a_field_shows_its_word(ctest_t *test) {
    check_select_beside_a_field(test, "Open", true);
    check_select_beside_a_field(test, "A very long option label that exceeds the width of the select field by quite a lot", false);
}

static void long_text_wraps_without_ellipsis(ctest_t *test) {
    const char *long_text = "This is a long line of text that should wrap cleanly inside the inline form width without ellipsis";
    JuiEngine *engine = inline_engine();
    uint32_t text_slot = slot_field_base;
    inline_open_form(360, 400, 100);
    inline_add_basic(text_slot, "note", "Text");
    inline_set_text(text_slot, 0, "text", long_text);
    inline_finish_form(&text_slot, 1);
    uint32_t text_node = inline_node_of(text_slot);
    uint32_t text_draws = 0;
    CHECK(test, sdk_width(engine->frame.size[text_node]) <= 360);
    CHECK(test, sdk_height(engine->frame.size[text_node]) > sdk_token(sdk_token_line_height_body));
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == text_node) {
            text_draws++;
            CHECK(test, !draw_has_ellipsis(draw));
        }
    }
    CHECK(test, text_draws > 0);
}

static void text_beside_a_field_keeps_one_line(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_row};
    inline_open_form(1000, 400, 100);
    inline_add_labeled_field(0, "Name", "/name", 0);
    inline_add_basic(slot_row, "note", "Text");
    inline_set_text(slot_row, 0, "text", "This note is longer than one field of the form is wide");
    inline_finish_form(kids, 2);
    uint32_t note = inline_node_of(slot_row);
    CHECK(test, sdk_width(engine->frame.size[note]) > field_width);
    CHECK_EQ_U64(test, sdk_height(engine->frame.size[note]), sdk_token(sdk_token_line_height_body));
}

static void tall_column_grows_its_line(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    uint32_t buttons[row_button_count];
    uint32_t kids[] = {slot_item_base + 0, slot_row, slot_item_base + 1};
    inline_open_form(500, 600, 100);
    inline_add_labeled_field(0, "Name", "/name", 0);
    add_buttons(slot_row, "Column", buttons);
    inline_add_labeled_field(1, "City", "/city", 0);
    inline_finish_form(kids, 3);
    uint32_t column = inline_node_of(slot_row);
    uint32_t bottom = sdk_top(engine->frame.point[column]) + sdk_height(engine->frame.size[column]);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[column]), sdk_top(engine->frame.point[inline_node_of(slot_field_base)]));
    CHECK(test, sdk_top(engine->frame.point[inline_node_of(kids[2])]) >= bottom);
}

int main(int argc, char **argv) {
    static const ctest_case_t cases[] = {
        {"wide_form_puts_all_on_one_line", wide_form_puts_all_on_one_line},
        {"narrow_form_wraps_lines", narrow_form_wraps_lines},
        {"error_in_any_place_grows_its_line", error_in_any_place_grows_its_line},
        {"error_grows_line_without_overlap", error_grows_line_without_overlap},
        {"large_text_at_narrow_width_fills_form", large_text_at_narrow_width_fills_form},
        {"small_control_is_as_wide_as_its_label", small_control_is_as_wide_as_its_label},
        {"short_items_take_minimum_scaled_width", short_items_take_minimum_scaled_width},
        {"tab_follows_reading_order", tab_follows_reading_order},
        {"alone_wider_than_form_clamps_to_form", alone_wider_than_form_clamps_to_form},
        {"five_fields_last_not_stretched", five_fields_last_not_stretched},
        {"three_fields_wrap_for_gaps", three_fields_wrap_for_gaps},
        {"unlabeled_item_aligns_with_fields", unlabeled_item_aligns_with_fields},
        {"long_text_field_does_not_overlap", long_text_field_does_not_overlap},
        {"row_of_buttons_wraps_in_narrow_form", row_of_buttons_wraps_in_narrow_form},
        {"select_long_choice_does_not_overflow", select_long_choice_does_not_overflow},
        {"select_beside_a_field_shows_its_word", select_beside_a_field_shows_its_word},
        {"text_beside_a_field_keeps_one_line", text_beside_a_field_keeps_one_line},
        {"tall_column_grows_its_line", tall_column_grows_its_line},
        {"long_text_wraps_without_ellipsis", long_text_wraps_without_ellipsis},
    };
    return ctest_run(argc, argv, "form_inline_test", cases, sizeof cases / sizeof cases[0]);
}
