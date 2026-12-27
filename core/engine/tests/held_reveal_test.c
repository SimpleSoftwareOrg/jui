#include <stdio.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_intro,
    slot_intro_body,
    slot_intro_a,
    slot_intro_b,
    slot_buttons,
    slot_buttons_body,
    slot_button_row,
    slot_button_first,
    slot_button_second,
    slot_label_first,
    slot_label_second,
    slot_gap_card,
    slot_gap_body,
    slot_gap_first = 32,
    slot_tall_card = 80,
    slot_tall_body = 81,
    slot_tall_text = 82,
    gap_cards = 8,
    gap_lines = 4,
    tall_lines = 24,
    screen_width = 320,
    screen_height = 480,
    max_layouts = 4,
    tab_reveal = 3,
    key_tab = records_key_named_base + records_named_tab,
    step_time = 2000000,
    fling_step = 16000
};

static JuiEngine engine;

static void add_text(uint32_t slot, const char *name, const char *body) {
    kit_component(&engine, slot, name, "Text");
    kit_text(&engine, slot, "text", body);
}

static void add_button(uint32_t slot, uint32_t label, const char *name, const char *text) {
    char label_name[32];
    snprintf(label_name, sizeof label_name, "%s_label", name);
    kit_component(&engine, slot, name, "Button");
    kit_child_at(&engine, slot, "child", label);
    kit_action(&engine, slot, "pick", "/picked");
    add_text(label, label_name, text);
}

static void add_card(uint32_t card, const uint32_t *lines, uint32_t count, const char *name) {
    char body_name[32];
    uint32_t body = card + 1;
    snprintf(body_name, sizeof body_name, "%s_body", name);
    kit_component(&engine, card, name, "Card");
    kit_child_at(&engine, card, "child", body);
    kit_component(&engine, body, body_name, "Column");
    kit_children(&engine, body, lines, count);
}

static void build_gap_cards(uint32_t *root_items, uint32_t *root_count) {
    char name[32];
    uint32_t next_slot = slot_gap_first;
    for (uint32_t i = 0; i < gap_cards; i++) {
        uint32_t card = slot_gap_card + i * 2;
        uint32_t lines[gap_lines];
        for (uint32_t line = 0; line < gap_lines; line++) {
            lines[line] = next_slot++;
            snprintf(name, sizeof name, "gap_%u_%u", i, line);
            add_text(lines[line], name, "Gap content line");
        }
        snprintf(name, sizeof name, "gap_%u", i);
        add_card(card, lines, gap_lines, name);
        root_items[(*root_count)++] = card;
    }
}

static void add_buttons_card(bool tall_buttons) {
    add_button(slot_button_first, slot_label_first, "btn_first", "First");
    add_button(slot_button_second, slot_label_second, "btn_second", "Second");
    if (tall_buttons) {
        uint32_t lines[tall_lines + 2];
        char name[32];
        for (uint32_t i = 0; i < tall_lines; i++) {
            lines[i] = slot_tall_text + i;
            snprintf(name, sizeof name, "tall_%u", i);
            add_text(lines[i], name, "Tall card filler line");
        }
        lines[tall_lines] = slot_button_first;
        lines[tall_lines + 1] = slot_button_second;
        add_card(slot_buttons, lines, tall_lines + 2, "buttons");
        return;
    }
    uint32_t row_items[] = {slot_button_first, slot_button_second};
    kit_component(&engine, slot_button_row, "button_row", "Row");
    kit_children(&engine, slot_button_row, row_items, 2);
    uint32_t card_items[] = {slot_button_row};
    add_card(slot_buttons, card_items, 1, "buttons");
}

static void open_page(bool tall_buttons) {
    uint32_t root_items[gap_cards + 4];
    uint32_t root_count = 0;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    add_text(slot_intro_a, "intro_a", "Intro heading line one");
    add_text(slot_intro_b, "intro_b", "Intro heading line two");
    uint32_t intro_lines[] = {slot_intro_a, slot_intro_b};
    add_card(slot_intro, intro_lines, 2, "intro");
    root_items[root_count++] = slot_intro;
    add_buttons_card(tall_buttons);
    root_items[root_count++] = slot_buttons;
    build_gap_cards(root_items, &root_count);
    kit_children(&engine, slot_root, root_items, root_count);
    jui_engine_frame(&engine);
}

static uint32_t focused_node(void) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].row == engine.focus.row && frame->targets[i].item == engine.focus.item) {
            return frame->targets[i].node;
        }
    }
    return jui_row_none;
}

static bool focused_visible(void) {
    uint32_t node = focused_node();
    if (node == jui_row_none) {
        return false;
    }
    const JuiFrame *frame = &engine.frame;
    JuiRect rect = {frame->point[node], frame->size[node]};
    return jui_frame_shown_rect(frame, node, &rect) && sdk_top(rect.point) < screen_height &&
           sdk_top(rect.point) + sdk_height(rect.size) > 0;
}

static void check_tab_back(ctest_t *test, int32_t distance, bool backward) {
    open_page(false);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    if (backward) {
        kit_key(&engine, key_tab, 0);
        jui_engine_frame(&engine);
    }
    uint32_t wanted = jui_component_row(&engine.tables, backward ? slot_button_first : slot_button_second);
    kit_scroll(&engine, 160, 240, distance);
    jui_engine_frame(&engine);
    uint32_t before = engine.builds;
    kit_key(&engine, key_tab, backward ? records_modifier_shift : 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, wanted);
    CHECK(test, focused_visible());
    CHECK(test, engine.builds - before <= max_layouts);
}

static void wheel_distances_tab_and_shift_tab(ctest_t *test) {
    static const int32_t distances[] = {600, 900, 1500};
    for (uint32_t i = 0; i < sizeof distances / sizeof *distances; i++) {
        check_tab_back(test, distances[i], false);
        check_tab_back(test, distances[i], true);
    }
}

static void finger_swipe_then_tab_shows_control_first_frame(ctest_t *test) {
    open_page(false);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){160, 420, step_time});
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){160, 220, step_time + fling_step});
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){160, 60, step_time + 2 * fling_step});
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){160, 60, step_time + 3 * fling_step});
    jui_engine_frame(&engine);
    kit_tick(&engine, step_time + 20 * fling_step);
    jui_engine_frame(&engine);
    uint32_t wanted = jui_component_row(&engine.tables, slot_button_second);
    uint32_t before = engine.builds;
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, wanted);
    CHECK(test, focused_visible());
    CHECK(test, !engine.drag.gliding);
    CHECK(test, engine.builds - before <= max_layouts);
}

static void tall_held_item_reveals_lower_control_first_frame(ctest_t *test) {
    open_page(true);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    uint32_t wanted = jui_component_row(&engine.tables, slot_button_second);
    kit_scroll(&engine, 160, 240, 1500);
    jui_engine_frame(&engine);
    uint32_t before = engine.builds;
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, wanted);
    CHECK(test, focused_visible());
    CHECK(test, engine.builds - before <= max_layouts);
}

static void pending_reveal_handles_cleared_focus(ctest_t *test) {
    open_page(false);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    kit_scroll(&engine, 160, 240, 900);
    jui_engine_frame(&engine);
    uint32_t offset = engine.frame.scrolls[0].offset;
    engine.focus.row = jui_row_none;
    engine.focus.item = jui_row_none;
    engine.focus.tab_pending = tab_reveal;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.tab_pending, 0);
    CHECK_EQ_U64(test, engine.frame.scrolls[0].offset, offset);
}

CTEST_SUITE("held_reveal",
            {"wheel_distances_tab_and_shift_tab", wheel_distances_tab_and_shift_tab},
            {"finger_swipe_then_tab_shows_control_first_frame", finger_swipe_then_tab_shows_control_first_frame},
            {"tall_held_item_reveals_lower_control_first_frame", tall_held_item_reveals_lower_control_first_frame},
            {"pending_reveal_handles_cleared_focus", pending_reveal_handles_cleared_focus})
