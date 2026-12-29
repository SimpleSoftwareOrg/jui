#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/frame.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_owner,
    slot_first,
    slot_second
};

static JuiEngine engine;

static void build_screen(const char *first, const char *second) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_owner, slot_first, slot_second};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 3);
    kit_component(&engine, slot_owner, "owner", "Slider");
    kit_bound(&engine, slot_owner, "min", "/chosen");
    kit_component(&engine, slot_first, "first", "Text");
    kit_text(&engine, slot_first, "text", first);
    kit_component(&engine, slot_second, "second", "Text");
    kit_text(&engine, slot_second, "text", second);
}

static void enter(void) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static uint32_t chosen_node(void) {
    return jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), (JuiBytes){(const uint8_t *)"/chosen", 7});
}

static bool entry_is(uint32_t index, const char *expected) {
    uint32_t item = jui_data_item(&engine.data, chosen_node(), index);
    return jui_data_kind(&engine.data, item) == jui_kind_string && kit_text_is(jui_data_text(&engine.data, item), expected);
}

static void flip(uint32_t cause, uint32_t slot) {
    engine.input_cause = cause;
    sdk_list_flip(kit_node_of(&engine, slot), kit_node_of(&engine, slot_owner), jui_basic_slider_min, jui_basic_text_text);
}

static uint32_t has(uint32_t slot) {
    return sdk_list_has(kit_node_of(&engine, slot), kit_node_of(&engine, slot_owner), jui_basic_slider_min, jui_basic_text_text);
}

static void empty_word_takes_first_choice_and_undoes(ctest_t *test) {
    build_screen("Malta", "Cuba");
    kit_data_text(&engine, "/chosen", "");
    enter();
    CHECK_EQ_U64(test, has(slot_first), 0);
    flip(1, slot_second);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, chosen_node()), 1);
    CHECK(test, entry_is(0, "Cuba"));
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, chosen_node()), jui_kind_string);
    CHECK(test, kit_text_is(jui_data_text(&engine.data, chosen_node()), ""));
    CHECK(test, jui_frame_redo(&engine, kit_surface));
    CHECK_EQ_U64(test, jui_data_count(&engine.data, chosen_node()), 1);
    CHECK(test, entry_is(0, "Cuba"));
}

static void word_is_kept_when_another_is_added(ctest_t *test) {
    build_screen("Malta", "Cuba");
    kit_data_text(&engine, "/chosen", "Malta");
    enter();
    CHECK_EQ_U64(test, has(slot_first), 1);
    CHECK_EQ_U64(test, has(slot_second), 0);
    flip(2, slot_second);
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, chosen_node()), jui_kind_array);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, chosen_node()), 2);
    CHECK(test, entry_is(0, "Malta") && entry_is(1, "Cuba"));
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, chosen_node()), jui_kind_string);
    CHECK(test, kit_text_is(jui_data_text(&engine.data, chosen_node()), "Malta"));
}

static void same_word_is_removed_to_empty_list(ctest_t *test) {
    build_screen("Tea", "Beer");
    kit_data_text(&engine, "/chosen", "Tea");
    enter();
    CHECK_EQ_U64(test, has(slot_first), 1);
    flip(3, slot_first);
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, chosen_node()), jui_kind_array);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, chosen_node()), 0);
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, chosen_node()), jui_kind_string);
    CHECK(test, kit_text_is(jui_data_text(&engine.data, chosen_node()), "Tea"));
}

static void number_and_bool_become_single_entry_list(ctest_t *test) {
    build_screen("Tea", "Beer");
    kit_data_number(&engine, "/chosen", 7);
    enter();
    CHECK_EQ_U64(test, has(slot_first), 0);
    flip(4, slot_second);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, chosen_node()), 1);
    CHECK(test, entry_is(0, "Beer"));
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, chosen_node()), jui_kind_number);
    JuiNumber num = jui_data_number(&engine.data, chosen_node());
    CHECK(test, num.mantissa == 7 && num.scale == 0);
    kit_data_flag(&engine, "/chosen", 1);
    enter();
    flip(5, slot_first);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, chosen_node()), 1);
    CHECK(test, entry_is(0, "Tea"));
    CHECK(test, jui_frame_undo(&engine, kit_surface));
    CHECK_EQ_U64(test, jui_data_kind(&engine.data, chosen_node()), jui_kind_bool);
    CHECK(test, jui_data_flag(&engine.data, chosen_node()));
}

static void unknown_word_stays_when_another_is_flipped(ctest_t *test) {
    build_screen("Cuba", "Malta");
    kit_data_text(&engine, "/chosen", "Atlantis");
    enter();
    CHECK_EQ_U64(test, has(slot_first), 0);
    CHECK_EQ_U64(test, has(slot_second), 0);
    flip(6, slot_first);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, chosen_node()), 2);
    CHECK(test, entry_is(0, "Atlantis") && entry_is(1, "Cuba"));
}

static uint32_t item_a11y(uint32_t list, uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = frame->first[list] + index;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node && frame->a11y[i].role == sdk_role_listitem) {
            return frame->a11y[i].flags;
        }
    }
    return 0;
}

static void selection_toggle_keeps_word(ctest_t *test) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_data_container(&engine, "/rows", records_value_array);
    kit_data_text(&engine, "/rows/0/id", "r1");
    kit_data_text(&engine, "/rows/1/id", "r2");
    kit_data_text(&engine, "/rows/0/name", "One");
    kit_data_text(&engine, "/rows/1/name", "Two");
    kit_data_text(&engine, "/picked", "r1");
    kit_component(&engine, slot_first, "row", "Text");
    kit_bound(&engine, slot_first, "text", "name");
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_first, "/rows");
    kit_bound(&engine, slot_root, "juiSelection", "/picked");
    kit_text(&engine, slot_root, "juiSelectionMode", "multiple");
    jui_engine_frame(&engine);
    uint32_t list = kit_node_of(&engine, slot_root);
    CHECK(test, (item_a11y(list, 0) & sdk_a11y_selected) != 0);
    CHECK(test, (item_a11y(list, 1) & sdk_a11y_selected) == 0);
    uint32_t top1 = sdk_top(engine.frame.point[engine.frame.first[list] + 1]) + 2;
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    kit_pointer(&engine, records_pointer_down, 5, top1);
    kit_key(&engine, ' ', records_modifier_control);
    jui_engine_frame(&engine);
    uint32_t picked = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), (JuiBytes){(const uint8_t *)"/picked", 7});
    CHECK_EQ_U64(test, jui_data_count(&engine.data, picked), 2);
    CHECK(test, kit_text_is(jui_data_text(&engine.data, jui_data_item(&engine.data, picked, 0)), "r1"));
    CHECK(test, kit_text_is(jui_data_text(&engine.data, jui_data_item(&engine.data, picked, 1)), "r2"));
}

CTEST_SUITE("list_word",
            {"empty_word_takes_first_choice_and_undoes", empty_word_takes_first_choice_and_undoes},
            {"word_is_kept_when_another_is_added", word_is_kept_when_another_is_added},
            {"same_word_is_removed_to_empty_list", same_word_is_removed_to_empty_list},
            {"number_and_bool_become_single_entry_list", number_and_bool_become_single_entry_list},
            {"unknown_word_stays_when_another_is_flipped", unknown_word_stays_when_another_is_flipped},
            {"selection_toggle_keeps_word", selection_toggle_keeps_word})
