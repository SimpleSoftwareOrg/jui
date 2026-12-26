#include <stdio.h>
#include <string.h>

#include "core/frame/scroll.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_third,
    slot_label,
    slot_item,
    view_width = 300,
    view_height = 200,
    long_total = 200,
    window_fill = 50,
    page_items = 20,
    end_offset = 100000,
    key_tab = records_key_named_base + records_named_tab,
    own_catalog = 1,
    own_hash = 0x5eed1736
};

static JuiEngine engine;
static uint8_t record_buf[256];
static const char range_name[] = "jui.visibleRange";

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

static void apply_weight(uint32_t slot, double weight) {
    RecordsWriter writer;
    records_writer_open(&writer, record_buf, sizeof record_buf, 1);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = kit_surface;
    record->component = slot;
    record->key = sdk_slot_weight;
    record->value = records_value_number;
    record->number = weight;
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

static void three_texts(const char *kind, bool rows) {
    static const uint32_t children[] = {slot_first, slot_second, slot_third};
    start_root(kind, rows, view_height);
    add_text(slot_first, "first", "One");
    add_text(slot_second, "second", "Two");
    add_text(slot_third, "third", "Three");
    kit_children(&engine, slot_root, children, 3);
    jui_engine_frame(&engine);
}

static uint32_t divider_count(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        count += draw->kind == jui_draw_rect && draw->style == sdk_box_divider ? 1 : 0;
    }
    return count;
}

static const JuiDraw *divider_at(uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_divider && seen++ == index) {
            return draw;
        }
    }
    return 0;
}

static uint32_t separator_count(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        count += engine.frame.a11y[i].role == sdk_role_separator ? 1 : 0;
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

static void check_touching_rows(ctest_t *test, const char *kind) {
    three_texts(kind, true);
    uint32_t first = kit_node_of(&engine, slot_first);
    uint32_t second = kit_node_of(&engine, slot_second);
    uint32_t third = kit_node_of(&engine, slot_third);
    uint32_t line = jui_host_token(sdk_token_border_width);
    uint32_t least = jui_host_token(sdk_token_line_height_body) + jui_host_token(sdk_token_gap) * 2;
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[first]), 0);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[first]), least);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[second]), least + line);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[third]), (least + line) * 2);
    CHECK_EQ_U64(test, divider_count(), 2);
    CHECK_EQ_U64(test, separator_count(), 0);
    const JuiDraw *top_line = divider_at(0);
    const JuiDraw *low_line = divider_at(1);
    CHECK(test, top_line != 0 && low_line != 0);
    if (top_line != 0 && low_line != 0) {
        CHECK_EQ_U64(test, sdk_top(top_line->point), least);
        CHECK_EQ_U64(test, sdk_width(top_line->size), view_width);
        CHECK_EQ_U64(test, sdk_height(top_line->size), line);
        CHECK_EQ_U64(test, sdk_top(low_line->point), least * 2 + line);
    }
    const JuiDraw *words = text_draw_of(first);
    CHECK(test, words != 0);
    if (words != 0) {
        CHECK_EQ_U64(test, sdk_top(words->point), jui_host_token(sdk_token_gap));
    }
}

static void rows_touch_and_have_one_line_between(ctest_t *test) {
    check_touching_rows(test, "Column");
    check_touching_rows(test, "List");
}

static void button_and_text_heights(ctest_t *test, uint32_t density, uint32_t scale, uint32_t want) {
    static const uint32_t children[] = {slot_first, slot_second};
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, density);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, records_motion_full, scale);
    start_root("Column", true, view_height);
    add_text(slot_first, "label", "Entry");
    kit_component(&engine, slot_second, "act", "Button");
    kit_text(&engine, slot_second, "variant", "borderless");
    kit_child_at(&engine, slot_second, "child", slot_label);
    add_text(slot_label, "act_label", "Open");
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);
    uint32_t text = kit_node_of(&engine, slot_first);
    uint32_t button = kit_node_of(&engine, slot_second);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[text]), want);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[button]), want);
    CHECK_EQ_U64(test, sdk_width(engine.frame.size[button]), view_width);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[button]), want + jui_host_token(sdk_token_border_width));
}

static void a_row_is_as_high_as_a_finger_needs(ctest_t *test) {
    button_and_text_heights(test, JUI_THEME_DENSITY_COMFORTABLE, 100, 38);
    button_and_text_heights(test, JUI_THEME_DENSITY_TOUCH, 100, 48);
    button_and_text_heights(test, JUI_THEME_DENSITY_COMFORTABLE, 150, 45);
    button_and_text_heights(test, JUI_THEME_DENSITY_COMFORTABLE, 200, 52);
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    (void)jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, records_motion_full, 100);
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

static void check_empty_at(ctest_t *test, uint32_t empty, bool heading) {
    static const uint32_t outer[] = {slot_item, slot_label};
    uint32_t children[] = {slot_first, slot_second, slot_third};
    start_root(heading ? "Column" : "List", !heading, view_height);
    uint32_t list = slot_root;
    if (heading) {
        add_text(slot_item, "heading", "Heading");
        kit_component(&engine, slot_label, "list", "List");
        apply_flag(slot_label, "juiRows", 1);
        kit_children(&engine, slot_root, outer, 2);
        list = slot_label;
    }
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
    uint32_t line = jui_host_token(sdk_token_border_width);
    CHECK_EQ_U64(test, sdk_top(frame->point[one]), top);
    CHECK_EQ_U64(test, sdk_top(frame->point[two]), top + sdk_height(frame->size[one]) + line);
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

static void send_rows(uint32_t from, uint32_t count) {
    static char path[48];
    kit_data_length(&engine, "/items", long_total);
    for (uint32_t i = from; i < from + count; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Row");
    }
}

static uint32_t ranges_sent(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t found = 0;
    for (uint32_t i = 0; i + sizeof range_name - 1 <= outbox.length; i++) {
        found += memcmp(outbox.bytes + i, range_name, sizeof range_name - 1) == 0 ? 1 : 0;
    }
    return found;
}

static void check_dividers_align(ctest_t *test, uint32_t list) {
    const JuiFrame *frame = &engine.frame;
    uint32_t line = jui_host_token(sdk_token_border_width);
    uint32_t end = frame->first[list] + frame->count[list];
    uint32_t prev = jui_row_none;
    for (uint32_t node = frame->first[list]; node < end; node++) {
        if (jui_frame_hidden(frame, node) || frame->size[node] == 0) {
            continue;
        }
        if (prev != jui_row_none) {
            uint32_t want = sdk_top(frame->point[node]) - line;
            CHECK_EQ_U64(test, want, sdk_top(frame->point[prev]) + sdk_height(frame->size[prev]));
            bool found = false;
            for (uint32_t i = 0; i < frame->draw_count; i++) {
                const JuiDraw *draw = &frame->draws[i];
                found = found || (draw->kind == jui_draw_rect && draw->style == sdk_box_divider && sdk_top(draw->point) == want);
            }
            CHECK(test, found);
        }
        prev = node;
    }
}

static void a_long_list_of_rows_scrolls_to_its_end(ctest_t *test) {
    start_root("List", true, view_height);
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    send_rows(0, window_fill);
    jui_engine_frame(&engine);
    uint32_t list = kit_node_of(&engine, slot_root);
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, list);
    CHECK(test, scroll != 0);
    CHECK_EQ_U64(test, scroll->remainder, 0);
    CHECK_EQ_U64(test, scroll->content, long_total * 38 + (long_total - 1));
    check_dividers_align(test, list);
    jui_engine_outbox_clear(&engine);
    jui_frame_scroll_to(&engine, list, end_offset);
    jui_engine_frame(&engine);
    CHECK(test, ranges_sent() >= 1);
    send_rows(long_total - window_fill, window_fill);
    jui_engine_frame(&engine);
    list = kit_node_of(&engine, slot_root);
    uint32_t last = engine.frame.first[list] + engine.frame.count[list] - 1;
    CHECK_EQ_U64(test, engine.frame.index[last], long_total - 1);
    check_dividers_align(test, list);
    jui_frame_scroll_to(&engine, list, 0);
    jui_engine_frame(&engine);
    list = kit_node_of(&engine, slot_root);
    scroll = jui_frame_scroll_of(&engine.frame, list);
    CHECK_EQ_U64(test, engine.frame.index[engine.frame.first[list]], 0);
    CHECK_EQ_U64(test, scroll->remainder, 0);
}

static void check_plain_stack(ctest_t *test, const char *kind) {
    three_texts(kind, false);
    uint32_t first = kit_node_of(&engine, slot_first);
    uint32_t second = kit_node_of(&engine, slot_second);
    uint32_t line_height = jui_host_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, divider_count(), 0);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[first]), line_height);
    CHECK_EQ_U64(test, sdk_top(engine.frame.point[second]), line_height + jui_host_token(sdk_token_gap));
}

static void without_the_property_nothing_moves(ctest_t *test) {
    check_plain_stack(test, "Column");
    check_plain_stack(test, "List");
}

static void horizontal_list_ignores_rows(ctest_t *test) {
    static const uint32_t children[] = {slot_first, slot_second};
    start_root("List", true, view_height);
    kit_text(&engine, slot_root, "direction", "horizontal");
    add_text(slot_first, "first", "One");
    add_text(slot_second, "second", "Two");
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);
    uint32_t first = kit_node_of(&engine, slot_first);
    uint32_t second = kit_node_of(&engine, slot_second);
    CHECK_EQ_U64(test, divider_count(), 0);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[first]), view_height);
    CHECK_EQ_U64(test, sdk_left(engine.frame.point[second]), sdk_width(engine.frame.size[first]) + jui_host_token(sdk_token_gap));
}

static void weighted_child_keeps_natural_height(ctest_t *test) {
    static const uint32_t children[] = {slot_first, slot_second};
    start_root("Column", true, view_height);
    add_text(slot_first, "first", "One");
    add_text(slot_second, "second", "Two");
    apply_weight(slot_first, 1);
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[kit_node_of(&engine, slot_first)]), 38);
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[kit_node_of(&engine, slot_second)]), 38);
}

static void page_column_with_rows_scrolls(ctest_t *test) {
    static uint32_t children[page_items];
    start_root("Column", true, view_height);
    add_text(slot_item, "entry", "Line");
    for (uint32_t i = 0; i < page_items; i++) {
        children[i] = slot_item;
    }
    kit_children(&engine, slot_root, children, page_items);
    jui_engine_frame(&engine);
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot_root));
    CHECK(test, scroll != 0);
    if (scroll != 0) {
        CHECK_EQ_U64(test, jui_scroll_limit(scroll), page_items * 38 + (page_items - 1) - view_height);
    }
}

static void selection_fills_the_whole_row(ctest_t *test) {
    start_root("List", true, view_height);
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_container(&engine, "/picked", records_value_array);
    kit_data_text(&engine, "/items/0/id", "a");
    kit_data_text(&engine, "/items/0/name", "Alpha");
    kit_data_text(&engine, "/items/1/id", "b");
    kit_data_text(&engine, "/items/1/name", "Beta");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_bound(&engine, slot_root, "juiSelection", "/picked");
    kit_text(&engine, slot_root, "juiSelectionMode", "single");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, kit_click(&engine, 10, 4), jui_apply_ok);
    jui_engine_frame(&engine);
    bool found = false;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_selection) {
            CHECK_EQ_U64(test, sdk_top(draw->point), 0);
            CHECK_EQ_U64(test, sdk_height(draw->size), 38);
            CHECK_EQ_U64(test, sdk_width(draw->size), view_width);
            found = true;
        }
    }
    CHECK(test, found);
}

static uint32_t hovered_grounds(const char *kind) {
    start_root("List", true, view_height);
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_container(&engine, "/picked", records_value_array);
    kit_data_text(&engine, "/items/0/id", "a");
    kit_component(&engine, slot_item, "item", kind);
    kit_text(&engine, slot_item, "variant", "borderless");
    kit_text(&engine, slot_item, "text", "Alpha");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_bound(&engine, slot_root, "juiSelection", "/picked");
    jui_engine_frame(&engine);
    (void)kit_pointer(&engine, records_pointer_move, 10, 4);
    jui_engine_frame(&engine);
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        count += draw->kind == jui_draw_rect && (draw->style & sdk_variant_hover << sdk_variant_shift) != 0 ? 1 : 0;
    }
    return count;
}

static void a_hovered_row_has_one_ground(ctest_t *test) {
    CHECK_EQ_U64(test, hovered_grounds("Button"), 1);
    CHECK_EQ_U64(test, hovered_grounds("Text"), 1);
}

static void button_focus_ring_stays_inside_row(ctest_t *test) {
    static const uint32_t children[] = {slot_first, slot_second};
    start_root("Column", true, view_height);
    kit_component(&engine, slot_first, "first", "Button");
    kit_text(&engine, slot_first, "variant", "borderless");
    kit_child_at(&engine, slot_first, "child", slot_label);
    add_text(slot_label, "one", "First");
    kit_component(&engine, slot_second, "second", "Button");
    kit_text(&engine, slot_second, "variant", "borderless");
    kit_child_at(&engine, slot_second, "child", slot_item);
    add_text(slot_item, "two", "Second");
    kit_children(&engine, slot_root, children, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, kit_key(&engine, key_tab, 0), jui_apply_ok);
    jui_engine_frame(&engine);
    bool ring = false;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_focus_ring) {
            CHECK_EQ_U64(test, sdk_top(draw->point), 0);
            CHECK_EQ_U64(test, sdk_height(draw->size), 38);
            ring = true;
        }
        CHECK(test, (draw->style & (sdk_variant_focused << sdk_variant_shift)) == 0 || draw->style == sdk_box_focus_ring);
    }
    CHECK(test, ring);
}

static SdkSize lifted_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(page_items, page_items) : 0;
}

static void lifted_constrain(SdkNode node, SdkSize max) {
    (void)max;
    sdk_overlay(node, sdk_overlay_modal);
}

static void lifted_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_overlay_box(node, point, size, sdk_box_card);
}

static const SdkComponent lifted[] = {{lifted_constrain, lifted_measure, lifted_paint, 0, sdk_value_lifted}};
static const SdkPackage lifted_package = {.abi_hash = sdk_abi_hash, .catalog_hash = own_hash, .component_count = 1, .components = lifted};

static void an_open_overlay_is_no_row(ctest_t *test) {
    static const uint32_t children[] = {slot_first, slot_second, slot_third};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_catalog(&engine, own_catalog, "own", own_hash);
    kit_viewport(&engine, view_width, view_height);
    kit_component(&engine, slot_root, "root", "Column");
    apply_flag(slot_root, "juiRows", 1);
    add_text(slot_first, "first", "One");
    kit_typed(&engine, slot_second, own_catalog, 0);
    add_text(slot_third, "third", "Three");
    kit_children(&engine, slot_root, children, 3);
    jui_engine_register(&engine, &lifted_package);
    jui_engine_frame(&engine);
    const JuiFrame *frame = &engine.frame;
    uint32_t over = kit_node_of(&engine, slot_second);
    uint32_t line = jui_host_token(sdk_token_border_width);
    CHECK_EQ_U64(test, frame->overlay_count, 1);
    CHECK_EQ_U64(test, frame->point[over], 0);
    CHECK_EQ_U64(test, frame->size[over], sdk_size(view_width, view_height));
    CHECK_EQ_U64(test, divider_count(), 1);
    CHECK_EQ_U64(test, sdk_top(frame->point[kit_node_of(&engine, slot_third)]), sdk_height(frame->size[kit_node_of(&engine, slot_first)]) + line);
}

static void a_group_in_a_row(const char *kind) {
    static const uint32_t outer[] = {slot_first, slot_second};
    static const uint32_t inner[] = {slot_label, slot_item};
    start_root("Column", true, view_height);
    add_text(slot_first, "first", "One");
    kit_component(&engine, slot_second, "group", kind);
    apply_flag(slot_second, "juiRows", 1);
    add_text(slot_label, "label", "Two");
    add_text(slot_item, "item", "Three");
    kit_children(&engine, slot_root, outer, 2);
    kit_children(&engine, slot_second, inner, 2);
    jui_engine_frame(&engine);
}

static void rows_in_a_row_have_no_line_above_the_first(ctest_t *test) {
    static const char *const kinds[] = {"Column", "List"};
    for (uint32_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        a_group_in_a_row(kinds[i]);
        const JuiFrame *frame = &engine.frame;
        uint32_t group = kit_node_of(&engine, slot_second);
        uint32_t top = sdk_top(frame->point[group]) + (i == 0 ? jui_host_token(sdk_token_gap) : 0);
        CHECK_EQ_U64(test, divider_count(), 2);
        CHECK_EQ_U64(test, sdk_top(frame->point[kit_node_of(&engine, slot_label)]), top);
        const JuiScroll *scroll = jui_frame_scroll_of(frame, group);
        CHECK(test, scroll == 0 || scroll->remainder == 0);
    }
}

CTEST_SUITE("quiet_rows",
            { "a_hovered_row_has_one_ground", a_hovered_row_has_one_ground },
            { "an_open_overlay_is_no_row", an_open_overlay_is_no_row },
            { "rows_in_a_row_have_no_line_above_the_first", rows_in_a_row_have_no_line_above_the_first },
            { "rows_touch_and_have_one_line_between", rows_touch_and_have_one_line_between },
            { "a_row_is_as_high_as_a_finger_needs", a_row_is_as_high_as_a_finger_needs },
            { "a_hidden_child_is_no_row", a_hidden_child_is_no_row },
            { "an_empty_child_of_a_list_is_no_row", an_empty_child_of_a_list_is_no_row },
            { "a_card_stays_in_its_row", a_card_stays_in_its_row },
            { "a_long_list_of_rows_scrolls_to_its_end", a_long_list_of_rows_scrolls_to_its_end },
            { "without_the_property_nothing_moves", without_the_property_nothing_moves },
            { "horizontal_list_ignores_rows", horizontal_list_ignores_rows },
            { "weighted_child_keeps_natural_height", weighted_child_keeps_natural_height },
            { "page_column_with_rows_scrolls", page_column_with_rows_scrolls },
            { "selection_fills_the_whole_row", selection_fills_the_whole_row },
            { "button_focus_ring_stays_inside_row", button_focus_ring_stays_inside_row })
