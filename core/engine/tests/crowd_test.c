#include <stdio.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_cards,
    slot_more_cards,
    slot_card,
    slot_lines,
    slot_line,
    slot_button,
    slot_label = slot_button + 8,
    slot_page = slot_label + 8,
    slot_probe,
    buttons = 8,
    probe_catalog = 1,
    probe_hash = 0x1234abcd,
    probe_side = 10,
    card_nodes = 1 + buttons * 2,
    cards = 200,
    lines = 60,
    inner_lines = 30,
    few_lines = 5,
    tall_screen = 20,
    cards_in_tall_screen = 35,
    uneven_step = 7,
    uneven_parts = 12,
    many_cards = 100000,
    rest_us = 100000,
    scrolled_cards = 100,
    screen_width = 400,
    screen_height = 600,
    text_bytes = 32
};

static JuiEngine engine;
static uint32_t layouts;

static SdkSize probe_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(probe_side, probe_side) : 0;
}

static void probe_paint(SdkNode node, SdkPoint point, SdkSize size) {
    layouts += node != sdk_node_none ? 1 : 0;
    sdk_rect(point, size, sdk_box_card);
}

static const SdkComponent probe_components[] = {{0, probe_measure, probe_paint, 0, 0}};
static const SdkPackage probe = {.abi_hash = sdk_abi_hash, .catalog_hash = probe_hash, .component_count = 1, .components = probe_components};
static char name[text_bytes];

static void put_card(void) {
    static uint32_t children[buttons];
    kit_component(&engine, slot_card, "card", "Column");
    for (uint32_t i = 0; i < buttons; i++) {
        children[i] = slot_button + i;
        snprintf(name, sizeof name, "button%u", i);
        kit_component(&engine, slot_button + i, name, "Button");
        kit_child_at(&engine, slot_button + i, "child", slot_label + i);
        snprintf(name, sizeof name, "label%u", i);
        kit_component(&engine, slot_label + i, name, "Text");
        kit_text(&engine, slot_label + i, "text", "Set");
    }
    kit_children(&engine, slot_card, children, buttons);
}

static void put_list(uint32_t slot, const char *identifier, uint32_t item, const char *path) {
    kit_component(&engine, slot, identifier, "List");
    kit_template(&engine, slot, item, path);
}

static void start(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
}

static void put_rows(const char *path, uint32_t count) {
    kit_data_length(&engine, path, count);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(name, sizeof name, "%s/%u", path, i);
        kit_data_text(&engine, name, "Row");
    }
}

static void one_list(uint32_t count) {
    start();
    put_list(slot_root, "root", slot_card, "/cards");
    put_card();
    put_rows("/cards", count);
    jui_engine_frame(&engine);
}

static uint32_t subtree(uint32_t top) {
    uint32_t count = 0;
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        count += jui_frame_within(&engine.frame, node, top) ? 1 : 0;
    }
    return count;
}

static uint32_t whole_cards(ctest_t *test) {
    uint32_t count = 0;
    uint32_t row = jui_component_row(&engine.tables, slot_card);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row) {
            CHECK_EQ_U64(test, subtree(node), card_nodes);
            count++;
        }
    }
    return count;
}

static uint32_t built(uint32_t slot) {
    return engine.frame.count[kit_node_of(&engine, slot)];
}

static bool view_is_filled(uint32_t slot) {
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, slot);
    const JuiScroll *scroll = jui_frame_scroll_of(frame, list);
    uint32_t last = frame->first[list] + frame->count[list] - 1;
    uint32_t end = sdk_top(frame->point[last]) + sdk_height(frame->size[last]);
    uint32_t view_end = sdk_top(scroll->rect.point) + sdk_height(scroll->rect.size) + scroll->remainder;
    return end >= view_end || frame->index[last] + 1 == (slot == slot_lines ? lines : cards);
}

static void every_built_card_is_whole(ctest_t *test) {
    one_list(cards);
    uint32_t count = whole_cards(test);
    CHECK_EQ_U64(test, count, (jui_frame_node_cap - 1) / card_nodes);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void a_list_that_fits_is_not_cut(ctest_t *test) {
    uint32_t most = (jui_frame_node_cap - 1) / card_nodes;
    one_list(most);
    CHECK_EQ_U64(test, whole_cards(test), most);
    CHECK_EQ_U64(test, engine.frame.crowd, 0);
}

static void a_flick_never_shows_an_empty_view(ctest_t *test) {
    one_list(cards);
    uint32_t before = UINT32_MAX;
    for (uint32_t turn = 0; turn < cards && jui_frame_scrolled(&engine, 0) != before; turn++) {
        before = jui_frame_scrolled(&engine, 0);
        kit_scroll(&engine, 1, 1, screen_height * 2);
        jui_engine_frame(&engine);
        CHECK(test, view_is_filled(slot_root));
        CHECK_EQ_U64(test, engine.frame.refused, 0);
    }
    const JuiFrame *frame = &engine.frame;
    CHECK_EQ_U64(test, frame->index[frame->first[0] + frame->count[0] - 1], cards - 1);
}

static uint32_t focused_card(void) {
    uint32_t target = jui_row_none;
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        const JuiTarget *each = &engine.frame.targets[i];
        target = each->row == engine.focus.row && each->item == engine.focus.item ? i : target;
    }
    return target != jui_row_none ? engine.frame.index[engine.frame.targets[target].node] : jui_row_none;
}

static void tab_reaches_the_last_card(ctest_t *test) {
    one_list(cards);
    uint32_t focused = 0;
    for (uint32_t i = 0; i < cards * buttons; i++) {
        kit_key(&engine, records_key_named_base + records_named_tab, 0);
        jui_engine_frame(&engine);
        focused = focused_card();
        CHECK_EQ_U64(test, focused, i / buttons);
    }
    CHECK_EQ_U64(test, focused, cards - 1);
}

static void a_held_card_is_never_the_one_left_out(ctest_t *test) {
    one_list(cards);
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    jui_engine_frame(&engine);
    kit_scroll(&engine, 1, 1, UINT16_MAX);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, focused_card(), 0);
    CHECK(test, engine.frame.index[engine.frame.first[0] + 1] > 1);
    (void)whole_cards(test);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void put_uneven_cards(void) {
    kit_component(&engine, slot_card, "card", "Column");
    kit_template(&engine, slot_card, slot_button, "parts");
    kit_component(&engine, slot_button, "button", "Button");
    kit_child_at(&engine, slot_button, "child", slot_label);
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Set");
    kit_data_length(&engine, "/cards", cards);
    for (uint32_t i = 0; i < cards; i++) {
        char parts[text_bytes];
        snprintf(parts, sizeof parts, "/cards/%u/parts", i);
        put_rows(parts, 1 + i * uneven_step % uneven_parts);
    }
}

static void two_lists(const char *type, uint32_t first, uint32_t second) {
    const uint32_t children[] = {first, second};
    start();
    kit_component(&engine, slot_root, "root", type);
    kit_children(&engine, slot_root, children, 2);
    put_list(slot_cards, "cards", slot_card, "/cards");
    put_list(slot_lines, "lines", slot_line, "/lines");
    kit_number(&engine, slot_cards, "weight", 1);
    kit_number(&engine, slot_lines, "weight", 1);
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "A line");
    put_card();
    put_rows("/cards", cards);
    put_rows("/lines", lines);
    jui_engine_frame(&engine);
}

static void both_views_are_filled(ctest_t *test) {
    (void)whole_cards(test);
    CHECK(test, view_is_filled(slot_cards));
    CHECK(test, view_is_filled(slot_lines));
    CHECK(test, built(slot_cards) < jui_list_window);
    CHECK(test, built(slot_lines) < jui_list_window);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void two_lists_side_by_side_share_the_nodes(ctest_t *test) {
    two_lists("Row", slot_cards, slot_lines);
    both_views_are_filled(test);
}

static void the_order_of_two_lists_does_not_matter(ctest_t *test) {
    two_lists("Column", slot_cards, slot_lines);
    both_views_are_filled(test);
    uint32_t kept_cards = built(slot_cards);
    uint32_t kept_lines = built(slot_lines);
    two_lists("Column", slot_lines, slot_cards);
    both_views_are_filled(test);
    CHECK_EQ_U64(test, built(slot_cards), kept_cards);
    CHECK_EQ_U64(test, built(slot_lines), kept_lines);
}

static void put_three_lists(uint32_t slot, const char *identifier, const char *type) {
    static const uint32_t children[] = {slot_cards, slot_more_cards, slot_lines};
    kit_component(&engine, slot, identifier, type);
    kit_children(&engine, slot, children, 3);
    put_list(slot_cards, "cards", slot_card, "/cards");
    put_list(slot_more_cards, "more_cards", slot_card, "/cards");
    put_list(slot_lines, "lines", slot_line, "/lines");
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "A line");
    put_rows("/lines", lines);
}

static void three_lists(ctest_t *test, const char *type) {
    start();
    put_three_lists(slot_root, "root", type);
    put_card();
    put_rows("/cards", cards);
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.crowd > 0);
    CHECK(test, view_is_filled(slot_cards));
    CHECK(test, view_is_filled(slot_more_cards));
    CHECK(test, view_is_filled(slot_lines));
    uint32_t built_lines = built(slot_lines);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, built(slot_lines), built_lines);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void short_lines_fill_their_view_in_the_first_frame(ctest_t *test) {
    three_lists(test, "Row");
}

static void a_page_that_scrolls_gives_its_lists_the_same_height_at_once(ctest_t *test) {
    three_lists(test, "List");
    CHECK_EQ_U64(test, sdk_height(engine.frame.size[kit_node_of(&engine, slot_lines)]), screen_height);
}

static void too_many_in_view(ctest_t *test, uint32_t count) {
    start();
    kit_viewport(&engine, screen_width, screen_height * tall_screen);
    put_list(slot_root, "root", slot_card, "/cards");
    put_card();
    put_rows("/cards", count);
    jui_engine_frame(&engine);
    uint32_t whole = whole_cards(test);
    CHECK(test, whole > 1 && whole < count);
    CHECK_EQ_U64(test, engine.frame.refused, 1);
}

static void a_view_that_cannot_be_filled_is_refused(ctest_t *test) {
    too_many_in_view(test, cards);
}

static void a_view_with_room_for_all_is_refused_too(ctest_t *test) {
    too_many_in_view(test, cards_in_tall_screen);
}

static void the_last_frame_does_not_change_the_answer(ctest_t *test) {
    one_list(cards);
    uint32_t crowd = engine.frame.crowd;
    uint32_t nodes = engine.frame.nodes;
    for (uint32_t start_at = 0; start_at <= jui_list_window * 2; start_at++) {
        engine.frame.crowd = start_at;
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, engine.frame.crowd, crowd);
        CHECK_EQ_U64(test, engine.frame.nodes, nodes);
    }
}

static void a_page_that_fits_again_is_built_in_full(ctest_t *test) {
    one_list(cards);
    CHECK(test, engine.frame.crowd > 0);
    put_rows("/cards", 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.crowd, 0);
    CHECK_EQ_U64(test, whole_cards(test), 2);
}

static void the_request_for_rows_names_those_in_view(ctest_t *test) {
    start();
    put_list(slot_root, "root", slot_card, "/cards");
    put_card();
    kit_data_length(&engine, "/cards", many_cards);
    jui_engine_frame(&engine);
    uint32_t extent = kit_item_step(&engine, 0);
    kit_scroll(&engine, 1, 1, (int32_t)(extent * scrolled_cards));
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_frame_scrolled(&engine, 0), extent * scrolled_cards);
    kit_tick(&engine, engine.clock + rest_us);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.windows[0].first, scrolled_cards);
    CHECK_EQ_U64(test, engine.windows[0].count, (screen_height + extent - 1) / extent);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void a_list_in_a_card_keeps_its_items(ctest_t *test) {
    start();
    put_list(slot_root, "root", slot_lines, "/cards");
    put_list(slot_lines, "lines", slot_line, "/lines");
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "A line");
    put_rows("/cards", cards);
    put_rows("/lines", inner_lines);
    jui_engine_frame(&engine);
    const JuiFrame *frame = &engine.frame;
    CHECK(test, frame->count[0] > 1);
    CHECK(test, frame->count[0] < jui_list_window);
    for (uint32_t card = frame->first[0]; card < frame->first[0] + frame->count[0]; card++) {
        CHECK_EQ_U64(test, frame->count[card], inner_lines);
    }
    CHECK_EQ_U64(test, frame->refused, 0);
}

static void one_card_over_the_node_cap_is_refused(ctest_t *test) {
    start();
    put_list(slot_root, "root", slot_card, "/cards");
    kit_component(&engine, slot_card, "card", "Column");
    kit_template(&engine, slot_card, slot_lines, "/lines");
    kit_component(&engine, slot_lines, "part", "Column");
    kit_template(&engine, slot_lines, slot_line, "/lines");
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "A line");
    put_rows("/cards", 1);
    put_rows("/lines", inner_lines);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.nodes, jui_frame_node_cap);
    CHECK(test, engine.frame.refused >= 2 + inner_lines * (1 + inner_lines) - jui_frame_node_cap);
    CHECK(test, engine.frame.draw_count > 0);
}

static void three_lists_beside_a_probe(ctest_t *test) {
    static const uint32_t page[] = {slot_probe, slot_page};
    start();
    kit_catalog(&engine, probe_catalog, "https://example.org/probe.json", probe_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, &probe), jui_package_ok);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, page, 2);
    kit_typed(&engine, slot_probe, probe_catalog, 0);
    put_three_lists(slot_page, "page", "Row");
    kit_number(&engine, slot_page, "weight", 1);
    put_uneven_cards();
    layouts = 0;
    jui_engine_frame(&engine);
}

static uint32_t most_layouts(ctest_t *test, int32_t delta) {
    uint32_t most = 0;
    for (uint32_t turn = 0; turn < cards; turn++) {
        kit_scroll(&engine, 1, screen_height / 2, delta < 0 ? delta - (int32_t)turn : delta + (int32_t)turn);
        layouts = 0;
        jui_engine_frame(&engine);
        most = layouts > most ? layouts : most;
        CHECK_EQ_U64(test, engine.frame.refused, 0);
    }
    return most;
}

static void a_frame_is_laid_out_at_most_twice(ctest_t *test) {
    three_lists_beside_a_probe(test);
    CHECK_EQ_U64(test, layouts, 2);
    CHECK(test, view_is_filled(slot_lines));
    CHECK(test, most_layouts(test, screen_height) <= 2);
}

static void a_fast_way_up_takes_at_most_three_layouts(ctest_t *test) {
    three_lists_beside_a_probe(test);
    kit_scroll(&engine, 1, screen_height / 2, UINT16_MAX);
    jui_engine_frame(&engine);
    CHECK(test, most_layouts(test, -(int32_t)screen_height) <= 3);
    CHECK_EQ_U64(test, engine.frame.index[engine.frame.first[kit_node_of(&engine, slot_cards)]], 0);
}

static void a_list_scrolled_to_its_end_is_not_refused(ctest_t *test) {
    three_lists(test, "Row");
    for (uint32_t turn = 0; turn < cards; turn++) {
        kit_scroll(&engine, 1, 1, screen_height * 2);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, engine.frame.refused, 0);
    }
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, slot_cards);
    CHECK_EQ_U64(test, frame->index[frame->first[list] + frame->count[list] - 1], cards - 1);
    CHECK(test, frame->crowd > 0);
}

static void a_short_list_in_a_page_that_scrolls_is_not_refused(ctest_t *test) {
    static const uint32_t children[] = {slot_lines, slot_cards};
    start();
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, children, 2);
    put_list(slot_cards, "cards", slot_card, "/cards");
    put_list(slot_lines, "lines", slot_line, "/lines");
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "A line");
    put_card();
    put_rows("/cards", cards);
    put_rows("/lines", few_lines);
    jui_engine_frame(&engine);
    uint32_t list = kit_node_of(&engine, slot_lines);
    CHECK(test, engine.frame.crowd > 0);
    CHECK(test, sdk_height(engine.frame.size[list]) < screen_height);
    CHECK_EQ_U64(test, built(slot_lines), few_lines);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

CTEST_SUITE("crowd",
            { "every_built_card_is_whole", every_built_card_is_whole },
            { "a_list_that_fits_is_not_cut", a_list_that_fits_is_not_cut },
            { "a_flick_never_shows_an_empty_view", a_flick_never_shows_an_empty_view },
            { "tab_reaches_the_last_card", tab_reaches_the_last_card },
            { "a_held_card_is_never_the_one_left_out", a_held_card_is_never_the_one_left_out },
            { "two_lists_side_by_side_share_the_nodes", two_lists_side_by_side_share_the_nodes },
            { "the_order_of_two_lists_does_not_matter", the_order_of_two_lists_does_not_matter },
            { "short_lines_fill_their_view_in_the_first_frame", short_lines_fill_their_view_in_the_first_frame },
            { "a_page_that_scrolls_gives_its_lists_the_same_height_at_once", a_page_that_scrolls_gives_its_lists_the_same_height_at_once },
            { "one_card_over_the_node_cap_is_refused", one_card_over_the_node_cap_is_refused },
            { "a_frame_is_laid_out_at_most_twice", a_frame_is_laid_out_at_most_twice },
            { "a_fast_way_up_takes_at_most_three_layouts", a_fast_way_up_takes_at_most_three_layouts },
            { "a_view_with_room_for_all_is_refused_too", a_view_with_room_for_all_is_refused_too },
            { "a_list_scrolled_to_its_end_is_not_refused", a_list_scrolled_to_its_end_is_not_refused },
            { "a_short_list_in_a_page_that_scrolls_is_not_refused", a_short_list_in_a_page_that_scrolls_is_not_refused },
            { "a_view_that_cannot_be_filled_is_refused", a_view_that_cannot_be_filled_is_refused },
            { "the_last_frame_does_not_change_the_answer", the_last_frame_does_not_change_the_answer },
            { "a_page_that_fits_again_is_built_in_full", a_page_that_fits_again_is_built_in_full },
            { "the_request_for_rows_names_those_in_view", the_request_for_rows_names_those_in_view },
            { "a_list_in_a_card_keeps_its_items", a_list_in_a_card_keeps_its_items })
