#include <string.h>

#include "core/frame/scroll.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_third,
    slot_label,
    slot_item,
    slot_line,
    view_width = 300,
    view_height = 200
};

static JuiEngine engine;
static uint8_t record_buf[256];

static void apply_flag(uint32_t slot, const char *key, uint32_t value) {
    RecordsWriter writer;
    records_writer_open(&writer, record_buf, sizeof record_buf, 1);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->number = value != 0 ? 1 : 0;
    record->key_name = records_writer_tail(&writer, key, (uint32_t)strlen(key));
    JuiBytes bytes = {record_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void start_root(const char *kind, bool rows, uint32_t height) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, height);
    kit_component(&engine, slot_root, "root", kind);
    if (rows) {
        apply_flag(slot_root, "juiRows", 1);
    }
}

static void add_text(uint32_t slot, const char *name, const char *words) {
    kit_component(&engine, slot, name, "Text");
    kit_text(&engine, slot, "text", words);
}

static uint32_t divider_count(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        count += draw->kind == jui_draw_rect && draw->style == sdk_box_divider ? 1 : 0;
    }
    return count;
}

static const JuiDraw *text_draw_of(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == node) {
            return draw;
        }
    }
    return 0;
}

static void a_hidden_child_is_no_row(ctest_t *test) {
    static const uint32_t children[] = {slot_first, slot_second, slot_third};
    start_root("Column", true, view_height);
    add_text(slot_first, "first", "First");
    kit_component(&engine, slot_second, "empty", "Column");
    add_text(slot_third, "third", "Third");
    kit_children(&engine, slot_root, children, 3);
    jui_engine_frame(&engine);
    uint32_t first = kit_node_of(&engine, slot_first);
    uint32_t third = kit_node_of(&engine, slot_third);
    uint32_t line = jui_host_token(sdk_token_border_width);
    CHECK_EQ_U64(test, divider_count(), 1);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[third]), sdk_height(engine.frame.size[first]) + line);
}

static uint32_t list_of(bool heading) {
    static const uint32_t outer[] = {slot_item, slot_label};
    start_root(heading ? "Column" : "List", !heading, view_height);
    if (!heading) {
        return slot_root;
    }
    add_text(slot_item, "heading", "Heading");
    kit_component(&engine, slot_label, "list", "List");
    apply_flag(slot_label, "juiRows", 1);
    kit_children(&engine, slot_root, outer, 2);
    return slot_label;
}

static void check_empty_at(ctest_t *test, uint32_t empty, bool heading) {
    uint32_t children[] = {slot_first, slot_second, slot_third};
    uint32_t list = list_of(heading);
    add_text(slot_first, "first", "First");
    add_text(slot_second, "second", "Second");
    kit_component(&engine, slot_third, "empty", "Column");
    children[2] = children[empty];
    children[empty] = slot_third;
    kit_children(&engine, list, children, 3);
    jui_engine_frame(&engine);
    const JuiFrame *frame = &engine.frame;
    uint32_t top = sdk_top(frame->point[kit_node_of(&engine, list)]);
    uint32_t one = kit_node_of(&engine, children[empty == 0 ? 1 : 0]);
    uint32_t two = kit_node_of(&engine, children[empty == 2 ? 1 : 2]);
    CHECK_EQ_U64(test, sdk_top(frame->point[one]), top);
    CHECK_EQ_U64(test, sdk_top(frame->point[two]), top + sdk_height(frame->size[one]) + jui_host_token(sdk_token_border_width));
    CHECK(test, text_draw_of(one) != 0 && text_draw_of(two) != 0);
    CHECK_EQ_U64(test, divider_count(), 1);
    const JuiScroll *scroll = jui_frame_scroll_of(frame, kit_node_of(&engine, list));
    CHECK(test, scroll == 0 || (scroll->remainder == 0 && scroll->content <= view_height));
}

static void an_empty_child_of_a_list_is_no_row(ctest_t *test) {
    for (uint32_t empty = 0; empty < 3; empty++) {
        check_empty_at(test, empty, false);
        check_empty_at(test, empty, true);
    }
}

static void check_rows_in_rows(ctest_t *test, const char *kind) {
    static const uint32_t outer[] = {slot_first, slot_item};
    static const uint32_t inner[] = {slot_second, slot_third};
    start_root("Column", true, view_height);
    add_text(slot_first, "first", "First");
    kit_component(&engine, slot_item, "inner", kind);
    apply_flag(slot_item, "juiRows", 1);
    add_text(slot_second, "second", "Second");
    add_text(slot_third, "third", "Third");
    kit_children(&engine, slot_item, inner, 2);
    kit_children(&engine, slot_root, outer, 2);
    jui_engine_frame(&engine);
    const JuiFrame *frame = &engine.frame;
    uint32_t row = sdk_height(frame->size[kit_node_of(&engine, slot_first)]);
    uint32_t line = jui_host_token(sdk_token_border_width);
    const JuiDraw *words[] = {text_draw_of(kit_node_of(&engine, slot_first)), text_draw_of(kit_node_of(&engine, slot_second)),
                              text_draw_of(kit_node_of(&engine, slot_third))};
    CHECK(test, words[0] != 0 && words[1] != 0 && words[2] != 0);
    CHECK_EQ_U64(test, sdk_top(words[1]->point), sdk_top(words[0]->point) + row + line);
    CHECK_EQ_U64(test, sdk_top(words[2]->point), sdk_top(words[0]->point) + (row + line) * 2);
    CHECK_EQ_U64(test, sdk_height(frame->size[kit_node_of(&engine, slot_item)]), row * 2 + line);
    CHECK_EQ_U64(test, divider_count(), 2);
}

static void rows_in_rows_have_one_space(ctest_t *test) {
    check_rows_in_rows(test, "Column");
    check_rows_in_rows(test, "List");
}

static void a_card_stays_in_its_row(ctest_t *test) {
    static const uint32_t cards[] = {slot_first, slot_second};
    start_root("Column", true, view_height);
    add_text(slot_label, "words", "In a card");
    for (uint32_t i = 0; i < 2; i++) {
        kit_component(&engine, cards[i], i == 0 ? "one" : "two", "Card");
        kit_child_at(&engine, cards[i], "child", slot_label);
    }
    kit_children(&engine, slot_root, cards, 2);
    jui_engine_frame(&engine);
    uint32_t seen = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_card) {
            CHECK_EQ_U64(test, draw->point, engine.frame.point[draw->node]);
            CHECK_EQ_U64(test, draw->size, engine.frame.size[draw->node]);
            seen++;
        }
    }
    CHECK_EQ_U64(test, seen, 2);
}

static void add_button(uint32_t slot, const char *variant) {
    kit_component(&engine, slot, "button", "Button");
    kit_text(&engine, slot, "variant", variant);
    kit_child_at(&engine, slot, "child", slot_line);
}

static void add_words(void) {
    static const uint32_t words[] = {slot_label};
    kit_component(&engine, slot_line, "line", "Row");
    add_text(slot_label, "words", "Words");
    kit_number(&engine, slot_label, "weight", 1);
    kit_children(&engine, slot_line, words, 1);
}

static void rows_on_a_page(const char *kind, const char *variant) {
    static const uint32_t rows[] = {slot_first, slot_second};
    static const uint32_t outer[] = {slot_third, slot_item};
    start_root("Column", false, view_height);
    engine.viewport_record.device |= records_device_window;
    add_text(slot_third, "heading", "Heading");
    add_words();
    kit_component(&engine, slot_item, "rows", kind);
    apply_flag(slot_item, "juiRows", 1);
    add_text(slot_first, "plain", "Plain");
    add_button(slot_second, variant);
    kit_children(&engine, slot_item, rows, 2);
    kit_children(&engine, slot_root, outer, 2);
    jui_engine_frame(&engine);
}

static uint32_t words_at(uint32_t slot) {
    const JuiDraw *words = text_draw_of(kit_node_of(&engine, slot));
    return words != 0 ? sdk_left(words->point) : 0;
}

static uint32_t box_at(uint32_t slot) {
    return sdk_left(engine.frame.point[kit_node_of(&engine, slot)]);
}

static void check_reach(ctest_t *test, const char *kind) {
    uint32_t page = jui_host_token(sdk_token_card_padding);
    uint32_t pad = jui_host_token(sdk_token_control_padding);
    rows_on_a_page(kind, "borderless");
    uint32_t button = kit_node_of(&engine, slot_second);
    CHECK_EQ_U64(test, words_at(slot_third), page);
    CHECK_EQ_U64(test, words_at(slot_first), page);
    CHECK_EQ_U64(test, words_at(slot_label), page);
    CHECK_EQ_U64(test, box_at(slot_second), page - pad);
    CHECK_EQ_U64(test, sdk_width(engine.frame.size[button]), view_width - (page - pad) * 2);
    rows_on_a_page(kind, "primary");
    CHECK_EQ_U64(test, box_at(slot_second), page);
}

static void a_row_reaches_into_the_padding_of_the_page(ctest_t *test) {
    check_reach(test, "Column");
    check_reach(test, "List");
}

static void a_list_across_has_no_rows_to_reach(ctest_t *test) {
    static const uint32_t children[] = {slot_second};
    start_root("List", true, view_height);
    engine.viewport_record.device |= records_device_window;
    kit_text(&engine, slot_root, "direction", "horizontal");
    add_words();
    add_button(slot_second, "borderless");
    kit_children(&engine, slot_root, children, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, box_at(slot_second), jui_host_token(sdk_token_card_padding));
}

CTEST_SUITE("row_children",
            { "a_hidden_child_is_no_row", a_hidden_child_is_no_row },
            { "an_empty_child_of_a_list_is_no_row", an_empty_child_of_a_list_is_no_row },
            { "rows_in_rows_have_one_space", rows_in_rows_have_one_space },
            { "a_card_stays_in_its_row", a_card_stays_in_its_row },
            { "a_row_reaches_into_the_padding_of_the_page", a_row_reaches_into_the_padding_of_the_page },
            { "a_list_across_has_no_rows_to_reach", a_list_across_has_no_rows_to_reach })
