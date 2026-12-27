#include "ctest/ctest.h"
#include "form_inline_kit.h"

#include <string.h>

#include "core/frame/names.h"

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

static uint32_t scaled_limit(void) {
    uint32_t font = sdk_token(sdk_token_font_size_body);
    return field_width * (font > base_font ? font : base_font) / base_font;
}

static uint32_t draw_top_of_box(ctest_t *test, uint32_t node) {
    const JuiEngine *engine = inline_engine();
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        uint32_t box = draw->style & ((1u << sdk_variant_shift) - 1);
        if (draw->kind == jui_draw_rect && draw->node == node && box == sdk_box_field) {
            return sdk_top(draw->point);
        }
    }
    CHECK(test, false);
    return 0;
}

static uint32_t draw_top_of_text(ctest_t *test, const char *word, uint32_t *bottom_out) {
    const JuiEngine *engine = inline_engine();
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        if (draw->kind == jui_draw_text && draw->text_length == (uint32_t)strlen(word)) {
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

static uint32_t count_whole_label(const char *label) {
    const JuiEngine *engine = inline_engine();
    uint32_t whole = 0;
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        if (draw->kind == jui_draw_text && draw->text_length == (uint32_t)strlen(label) && !draw_has_ellipsis(draw)) {
            whole++;
        }
    }
    return whole;
}

static uint32_t count_required_marks(ctest_t *test, uint32_t item_slot) {
    const JuiEngine *engine = inline_engine();
    uint32_t item = inline_node_of(item_slot);
    uint32_t left = sdk_left(engine->frame.point[item]);
    uint32_t top = sdk_top(engine->frame.point[item]);
    uint32_t right = left + sdk_width(engine->frame.size[item]);
    uint32_t marks = 0;
    for (uint32_t i = 0; i < engine->frame.draw_count; i++) {
        const JuiDraw *draw = &engine->frame.draws[i];
        uint32_t box = draw->style & ((1u << sdk_variant_shift) - 1);
        if (draw->kind == jui_draw_rect && box == sdk_box_button_primary && sdk_left(draw->point) == left && sdk_top(draw->point) >= top) {
            CHECK(test, sdk_left(draw->point) + sdk_width(draw->size) <= right);
            marks++;
        }
    }
    return marks;
}

static void label_limit_scales_at_large_text(ctest_t *test) {
    const char *mid_label = "Include all records of this quarter";
    const char *long_label = "Include all archived records of this quarter and the previous year";
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_item_base + 2, slot_item_base + 3};
    inline_open_form(1000, 600, 150);
    add_text_item(0, mid_label, "Hi");
    add_text_item(1, long_label, "Ok");
    add_text_item(2, mid_label, "Yes");
    inline_set_number(kids[2], 1, 1);
    inline_add_labeled_field(3, "Name", "/name", 0);
    inline_finish_form(kids, four_fields);
    uint32_t limit = scaled_limit();
    uint32_t width_mid = sdk_width(engine->frame.size[inline_node_of(kids[0])]);
    uint32_t width_req = sdk_width(engine->frame.size[inline_node_of(kids[2])]);
    CHECK(test, limit > field_width);
    CHECK(test, width_mid > field_width && width_mid < limit);
    CHECK_EQ_U64(test, sdk_width(engine->frame.size[inline_node_of(kids[1])]), limit);
    CHECK(test, width_req > width_mid && width_req <= limit);
    CHECK_EQ_U64(test, count_whole_label(mid_label), 2);
    CHECK_EQ_U64(test, sdk_width(engine->frame.size[inline_node_of(kids[3])]), field_width);
    CHECK_EQ_U64(test, count_required_marks(test, kids[2]), 1);
}

static void add_own_label_item(uint32_t kind, const char *label, const char *error) {
    uint32_t item_slot = slot_item_base + 1;
    uint32_t field_slot = slot_field_base + 1;
    inline_add_form(item_slot, "own_item", item_kind);
    if (error != 0) {
        inline_set_text(item_slot, 3, "error", error);
    }
    inline_add_form(field_slot, "own_field", kind);
    if (label != 0) {
        inline_set_text(field_slot, 0, "label", label);
    }
    if (kind == select_kind) {
        inline_set_bound(field_slot, 1, "value", "/sel");
        inline_write_empty_array("/sel");
    } else if (kind == auto_complete_kind) {
        inline_set_bound(field_slot, 1, "value", "/ac");
        inline_write_data("/ac", "");
    } else if (kind == date_range_kind) {
        inline_set_bound(field_slot, 1, "start", "/start");
        inline_set_bound(field_slot, 2, "end", "/end");
        inline_write_data("/start", "2026-01-01");
        inline_write_data("/end", "2026-01-02");
    } else if (kind == money_input_kind) {
        inline_set_bound(field_slot, 1, "value", "/money");
        inline_set_text(field_slot, 2, "currency", "EUR");
    }
    inline_set_children(item_slot, &field_slot, 1);
}

static void check_own_label_kind(ctest_t *test, uint32_t kind, const char *error_item0, const char *error_item1) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    inline_open_form(1000, 400, 100);
    inline_add_labeled_field(0, "Name", "/name", error_item0);
    add_own_label_item(kind, "Own", error_item1);
    inline_add_button("Apply");
    inline_finish_form(kids, three_fields);
    uint32_t first_top = draw_top_of_box(test, inline_node_of(slot_field_base + 0));
    uint32_t own_top = draw_top_of_box(test, inline_node_of(slot_field_base + 1));
    uint32_t button_top = sdk_top(engine->frame.point[inline_node_of(slot_button)]);
    CHECK_EQ_U64(test, own_top, first_top);
    CHECK_EQ_U64(test, button_top, first_top);
}

static void own_label_controls_align_with_line(ctest_t *test) {
    static const uint32_t kinds[] = {select_kind, auto_complete_kind, date_range_kind, money_input_kind};
    for (uint32_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        check_own_label_kind(test, kinds[i], 0, 0);
        check_own_label_kind(test, kinds[i], "Missing value", 0);
        check_own_label_kind(test, kinds[i], 0, "Invalid choice");
    }
}

static void add_extra_button(uint32_t index, const char *label) {
    static const char *const button_names[] = {"b0", "b1", "b2"};
    static const char *const text_names[] = {"t0", "t1", "t2"};
    uint32_t button_slot = slot_row_button + index;
    uint32_t text_slot = slot_row_text + index;
    inline_add_basic(button_slot, button_names[index], "Button");
    inline_add_basic(text_slot, text_names[index], "Text");
    inline_set_text(text_slot, 0, "text", label);
    inline_set_children(button_slot, &text_slot, 1);
}

static void three_wrapped_lines_align_and_unlabeled_has_no_gap(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {
        slot_item_base + 0, slot_row_button + 0,
        slot_item_base + 1, slot_row_button + 1,
        slot_item_base + 2, slot_row_button + 2
    };
    inline_open_form(360, 600, 100);
    inline_add_labeled_field(0, "Query", "/q", 0);
    add_extra_button(0, "A");
    add_own_label_item(select_kind, "Role", 0);
    add_extra_button(1, "B");
    inline_add_labeled_field(2, 0, "/c", 0);
    add_extra_button(2, "C");
    inline_finish_form(kids, 6);
    uint32_t above = sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
    uint32_t item0 = inline_node_of(slot_item_base + 0);
    uint32_t item1 = inline_node_of(slot_item_base + 1);
    uint32_t item2 = inline_node_of(slot_item_base + 2);
    uint32_t top0 = draw_top_of_box(test, inline_node_of(slot_field_base + 0));
    uint32_t top1 = draw_top_of_box(test, inline_node_of(slot_field_base + 1));
    uint32_t top2 = draw_top_of_box(test, inline_node_of(slot_field_base + 2));
    CHECK_EQ_U64(test, top0, sdk_top(engine->frame.point[item0]) + above);
    CHECK_EQ_U64(test, top0, sdk_top(engine->frame.point[inline_node_of(slot_row_button + 0)]));
    CHECK_EQ_U64(test, top1, sdk_top(engine->frame.point[item1]) + above);
    CHECK_EQ_U64(test, top1, sdk_top(engine->frame.point[inline_node_of(slot_row_button + 1)]));
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[item2]) - top1, sdk_top(engine->frame.point[item1]) - top0);
    CHECK_EQ_U64(test, top2, sdk_top(engine->frame.point[item2]));
    CHECK_EQ_U64(test, top2, sdk_top(engine->frame.point[inline_node_of(slot_row_button + 2)]));
}

static void build_own_label_trio(uint32_t width, uint32_t scale) {
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    inline_open_form(width, 800, scale);
    inline_add_labeled_field(0, "Name", "/name", 0);
    add_own_label_item(select_kind, "Role", 0);
    inline_add_button("Go");
    inline_finish_form(kids, three_fields);
}

static void large_text_200_with_own_label_stays_inside(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    build_own_label_trio(360, 200);
    uint32_t prev_bottom = sdk_top(engine->frame.point[inline_node_of(slot_form)]);
    for (uint32_t i = 0; i < three_fields; i++) {
        uint32_t node = inline_node_of(kids[i]);
        CHECK(test, sdk_width(engine->frame.size[node]) <= 360);
        CHECK(test, sdk_top(engine->frame.point[node]) >= prev_bottom);
        prev_bottom = sdk_top(engine->frame.point[node]) + sdk_height(engine->frame.size[node]);
    }
    build_own_label_trio(1000, 200);
    uint32_t top0 = draw_top_of_box(test, inline_node_of(slot_field_base + 0));
    uint32_t top1 = draw_top_of_box(test, inline_node_of(slot_field_base + 1));
    uint32_t item0 = inline_node_of(slot_item_base + 0);
    uint32_t item1 = inline_node_of(slot_item_base + 1);
    uint32_t button = inline_node_of(slot_button);
    uint32_t form_right = sdk_left(engine->frame.point[inline_node_of(slot_form)]) + 1000;
    CHECK_EQ_U64(test, top1, top0);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[button]), top0);
    CHECK(test, sdk_left(engine->frame.point[item0]) + sdk_width(engine->frame.size[item0]) <= sdk_left(engine->frame.point[item1]));
    CHECK(test, sdk_left(engine->frame.point[item1]) + sdk_width(engine->frame.size[item1]) <= sdk_left(engine->frame.point[button]));
    CHECK(test, sdk_left(engine->frame.point[button]) + sdk_width(engine->frame.size[button]) <= form_right);
}

static void build_weighted_row_form(void) {
    uint32_t form_kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    uint32_t row_kids[] = {slot_form, slot_row_text + 0};
    uint32_t root_kids[] = {slot_row, slot_row_text + 1};
    inline_start_page(720, 900, 100);
    inline_add_basic(slot_root, "root", "Column");
    inline_add_basic(slot_row, "row", "Row");
    inline_add_form(slot_form, "form", form_kind);
    inline_set_number(slot_form, 0, layout_inline);
    inline_set_weight(slot_form, 1);
    inline_add_labeled_field(0, "Name", "/name", 0);
    add_own_label_item(select_kind, "Role", 0);
    inline_add_button("Go");
    inline_add_basic(slot_row_text + 0, "side", "Text");
    inline_set_text(slot_row_text + 0, 0, "text", "Side");
    inline_set_weight(slot_row_text + 0, 1);
    inline_add_basic(slot_row_text + 1, "after", "Text");
    inline_set_text(slot_row_text + 1, 0, "text", "After");
    inline_set_children(slot_form, form_kids, three_fields);
    inline_set_children(slot_row, row_kids, 2);
    inline_set_children(slot_root, root_kids, 2);
    jui_engine_frame(inline_engine());
}

static void form_in_weighted_row_pushes_next_below(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t form_kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    build_weighted_row_form();
    uint32_t last_bottom = 0;
    for (uint32_t i = 0; i < three_fields; i++) {
        uint32_t node = inline_node_of(form_kids[i]);
        uint32_t bottom = sdk_top(engine->frame.point[node]) + sdk_height(engine->frame.size[node]);
        last_bottom = bottom > last_bottom ? bottom : last_bottom;
    }
    uint32_t item0 = inline_node_of(slot_item_base + 0);
    uint32_t item1 = inline_node_of(slot_item_base + 1);
    CHECK(test, sdk_width(engine->frame.size[inline_node_of(slot_form)]) < 720);
    CHECK(test, sdk_top(engine->frame.point[item1]) >= sdk_top(engine->frame.point[item0]) + sdk_height(engine->frame.size[item0]));
    CHECK(test, sdk_top(engine->frame.point[inline_node_of(slot_row_text + 1)]) >= last_bottom);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]), draw_top_of_box(test, inline_node_of(slot_field_base + 1)));
}

static void select_label_arriving_and_clearing_moves_line(ctest_t *test) {
    JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    inline_open_form(1000, 400, 100);
    inline_add_labeled_field(0, 0, "/name", 0);
    add_own_label_item(select_kind, "", 0);
    inline_add_button("Go");
    inline_finish_form(kids, three_fields);
    uint32_t form = inline_node_of(slot_form);
    uint32_t form_top = sdk_top(engine->frame.point[form]);
    uint32_t form_height = sdk_height(engine->frame.size[form]);
    uint32_t above = sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 0)), form_top);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 1)), form_top);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]), form_top);
    inline_set_text(slot_field_base + 1, 0, "label", "Name");
    jui_engine_frame(engine);
    CHECK_EQ_U64(test, sdk_height(engine->frame.size[inline_node_of(slot_form)]), form_height + above);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 0)), form_top + above);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 1)), form_top + above);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]), form_top + above);
    inline_set_text(slot_field_base + 1, 0, "label", "");
    jui_engine_frame(engine);
    CHECK_EQ_U64(test, sdk_height(engine->frame.size[inline_node_of(slot_form)]), form_height);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 0)), form_top);
    CHECK_EQ_U64(test, draw_top_of_box(test, inline_node_of(slot_field_base + 1)), form_top);
    CHECK_EQ_U64(test, sdk_top(engine->frame.point[inline_node_of(slot_button)]), form_top);
}

static void item_and_select_both_labeled_show_both_and_align(ctest_t *test) {
    const JuiEngine *engine = inline_engine();
    uint32_t kids[] = {slot_item_base + 0, slot_item_base + 1, slot_button};
    inline_open_form(1000, 400, 100);
    inline_add_labeled_field(0, "Name", "/name", 0);
    add_own_label_item(select_kind, "Inner", 0);
    inline_set_text(slot_item_base + 1, 0, "label", "Outer");
    inline_add_button("Go");
    inline_finish_form(kids, three_fields);
    uint32_t outer_bottom = 0;
    uint32_t inner_bottom = 0;
    (void)draw_top_of_text(test, "Outer", &outer_bottom);
    uint32_t inner_top = draw_top_of_text(test, "Inner", &inner_bottom);
    uint32_t box0 = draw_top_of_box(test, inline_node_of(slot_field_base + 0));
    uint32_t box1 = draw_top_of_box(test, inline_node_of(slot_field_base + 1));
    uint32_t btn_top = sdk_top(engine->frame.point[inline_node_of(slot_button)]);
    CHECK(test, inner_top >= outer_bottom);
    CHECK(test, box1 >= inner_bottom);
    CHECK_EQ_U64(test, box1, box0);
    CHECK_EQ_U64(test, btn_top, box0);
}

int main(int argc, char **argv) {
    static const ctest_case_t cases[] = {
        {"label_limit_scales_at_large_text", label_limit_scales_at_large_text},
        {"own_label_controls_align_with_line", own_label_controls_align_with_line},
        {"three_wrapped_lines_align_and_unlabeled_has_no_gap", three_wrapped_lines_align_and_unlabeled_has_no_gap},
        {"large_text_200_with_own_label_stays_inside", large_text_200_with_own_label_stays_inside},
        {"form_in_weighted_row_pushes_next_below", form_in_weighted_row_pushes_next_below},
        {"select_label_arriving_and_clearing_moves_line", select_label_arriving_and_clearing_moves_line},
        {"item_and_select_both_labeled_show_both_and_align", item_and_select_both_labeled_show_both_and_align},
    };
    return ctest_run(argc, argv, "form_inline_labels_test", cases, sizeof cases / sizeof cases[0]);
}
