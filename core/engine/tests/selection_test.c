#include <stdio.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_list,
    slot_item,
    slot_child,
    item_count = 4,
    long_count = 90,
    small_step = 5,
    key_tab = records_key_named_base + records_named_tab,
    key_down = records_key_named_base + records_named_arrow_down,
    key_space = ' ',
    ink_catalog = 1,
    ink_hash = 0x5eed0002,
    badge_height = 32,
    slot_row = 40,
    slot_sign = 41
};

static JuiEngine engine;

static SdkSize badge_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(badge_height * 4, badge_height) : 0;
}

static void badge_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_scratch_clear();
    (void)sdk_scratch_put('3');
    sdk_rect(point, size, sdk_box_button_primary | sdk_variant_error << sdk_variant_shift);
    uint32_t style = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift;
    sdk_text_draw_width(node, sdk_ref_scratch, point, style | sdk_text_one_line | sdk_text_uncut);
}

static void dimmed_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_disable(node);
    sdk_ink(node, sdk_style_placeholder);
    sdk_place(sdk_child(node, 0), point, size);
}

static const SdkComponent ink_components[] = {{0, badge_measure, badge_paint, 0, 0}, {0, badge_measure, dimmed_paint, 0, 0}};
static const SdkPackage ink_package = {.abi_hash = sdk_abi_hash, .catalog_hash = ink_hash, .component_count = 2, .components = ink_components};

static uint32_t text_style_of(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        if (engine.frame.draws[i].kind == jui_draw_text && engine.frame.draws[i].node == node) {
            return engine.frame.draws[i].style & sdk_pack_mask;
        }
    }
    return UINT32_MAX;
}

static void put_items(const char *mode, uint32_t count) {
    static char path[32];
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_container(&engine, "/picked", records_value_array);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/items/%u/id", i);
        kit_data_number(&engine, path, 10 + i);
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Row");
    }
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_component(&engine, slot_list, "root", "List");
    kit_template(&engine, slot_list, slot_item, "/items");
    kit_bound(&engine, slot_list, "juiSelection", "/picked");
    kit_text(&engine, slot_list, "juiSelectionMode", mode);
    jui_engine_frame(&engine);
}

static void put_list(const char *mode) {
    put_items(mode, item_count);
}

static uint32_t item_top(uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, slot_list);
    return sdk_top(frame->point[frame->first[list] + index]) + 2;
}

static uint32_t flags_of(uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = frame->first[kit_node_of(&engine, slot_list)] + index;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node && frame->a11y[i].role == sdk_role_listitem) {
            return frame->a11y[i].flags;
        }
    }
    return 0;
}

static uint32_t picked_count(void) {
    uint32_t list = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), (JuiBytes){(const uint8_t *)"/picked", 7});
    return jui_data_count(&engine.data, list);
}

static void items_announce_their_selection(ctest_t *test) {
    put_list("multiple");
    CHECK_EQ_U64(test, kit_click(&engine, 5, item_top(1)), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK_EQ_U64(test, flags_of(1) & (sdk_a11y_has_selected | sdk_a11y_selected), sdk_a11y_has_selected | sdk_a11y_selected);
    CHECK_EQ_U64(test, flags_of(0) & (sdk_a11y_has_selected | sdk_a11y_selected), sdk_a11y_has_selected);
}

static void single_mode_keeps_one(ctest_t *test) {
    put_list("single");
    kit_click(&engine, 5, item_top(0));
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_down, 5, item_top(2));
    kit_key(&engine, key_space, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK_EQ_U64(test, kit_key(&engine, key_down, records_modifier_shift), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK(test, (flags_of(1) & sdk_a11y_selected) != 0 || (flags_of(3) & sdk_a11y_selected) != 0);
}

static void selection_writes_stay_out_of_the_undo_history(ctest_t *test) {
    put_list("multiple");
    kit_click(&engine, 5, item_top(2));
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), 0);
}

static void scroll_past(ctest_t *test, uint32_t steps) {
    uint32_t row = engine.focus.row;
    uint32_t item = engine.focus.item;
    for (uint32_t i = 0; i < steps; i++) {
        kit_scroll(&engine, 5, 50, small_step);
        jui_engine_frame(&engine);
        uint32_t builds = engine.builds;
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, engine.builds, builds + 1);
        CHECK(test, engine.focus.row == row && engine.focus.item == item);
    }
}

static void a_focused_item_above_the_view_costs_no_layout(ctest_t *test) {
    put_items("single", long_count);
    kit_click(&engine, 5, item_top(item_count));
    jui_engine_frame(&engine);
    scroll_past(test, long_count);
}

static void a_focused_child_above_the_view_costs_no_layout(ctest_t *test) {
    uint32_t children[long_count];
    put_list("single");
    for (uint32_t i = 0; i < long_count; i++) {
        children[i] = slot_child + i;
        kit_component(&engine, children[i], "child", "TextField");
    }
    kit_component(&engine, slot_list, "root", "List");
    kit_children(&engine, slot_list, children, long_count);
    jui_engine_frame(&engine);
    kit_click_at(&engine, (KitPlace){5, item_top(1), 1000000});
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_child + 1));
    scroll_past(test, long_count);
}

static void a_scrolled_list_has_its_tab_stop(ctest_t *test) {
    put_items("multiple", long_count);
    for (uint32_t i = 0; i < item_count; i++) {
        kit_scroll(&engine, 5, 50, i == 0 ? INT16_MAX : -100);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, kit_key(&engine, key_tab, 0), jui_apply_ok);
        jui_engine_frame(&engine);
        CHECK(test, engine.focus.row != jui_row_none);
        engine.focus.row = jui_row_none;
        engine.focus.item = jui_row_none;
    }
}

static void put_toned_button(const char *variant, uint32_t strong) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_component(&engine, slot_list, "root", "Button");
    kit_text(&engine, slot_list, "variant", variant);
    kit_child_at(&engine, slot_list, "child", slot_item);
    kit_component(&engine, slot_item, "label", "Text");
    kit_text(&engine, slot_item, "text", "Err");
    kit_text(&engine, slot_item, "variant", "caption");
    kit_text(&engine, slot_item, "juiTone", "error");
    if (strong != 0) {
        kit_number(&engine, slot_item, "juiStrong", 1);
    }
    jui_engine_frame(&engine);
}

static void toned_caption_in_primary_button_takes_its_ink_and_keeps_its_size(ctest_t *test) {
    put_toned_button("primary", 0);
    CHECK_EQ_U64(test, text_style_of(kit_node_of(&engine, slot_item)), sdk_style_badge);
    put_toned_button("primary", 1);
    CHECK_EQ_U64(test, text_style_of(kit_node_of(&engine, slot_item)), sdk_style_badge | sdk_text_strong);
}

static void a_tone_of_its_own_stays_in_a_borderless_button(ctest_t *test) {
    put_toned_button("borderless", 0);
    CHECK_EQ_U64(test, text_style_of(kit_node_of(&engine, slot_item)), sdk_style_caption | sdk_tone_error << sdk_text_tone_shift);
    kit_text(&engine, slot_list, "juiTone", "error");
    kit_text(&engine, slot_item, "juiTone", "quiet");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style_of(kit_node_of(&engine, slot_item)) & sdk_text_tones, 0);
}

static uint32_t icon_tone_of(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_icon && draw->node == node) {
            return draw->style & sdk_text_tones;
        }
    }
    return UINT32_MAX;
}

static void every_tone_reaches_words_and_signs_in_a_borderless_button(ctest_t *test) {
    static const char *const words[] = {"quiet", "accent", "success", "warning", "error"};
    static const uint32_t tones[] = {sdk_tone_quiet, sdk_tone_accent, sdk_tone_success, sdk_tone_warning, sdk_tone_error};
    static const uint32_t both[] = {slot_item, slot_sign};
    put_toned_button("borderless", 0);
    kit_component(&engine, slot_row, "row", "Row");
    kit_child_at(&engine, slot_list, "child", slot_row);
    kit_component(&engine, slot_sign, "sign", "Icon");
    kit_text(&engine, slot_sign, "name", "warning");
    kit_children(&engine, slot_row, both, 2);
    for (uint32_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        kit_text(&engine, slot_item, "juiTone", words[i]);
        kit_text(&engine, slot_sign, "juiTone", words[i]);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, text_style_of(kit_node_of(&engine, slot_item)) & sdk_text_tones, tones[i] << sdk_text_tone_shift);
        CHECK_EQ_U64(test, icon_tone_of(kit_node_of(&engine, slot_sign)), tones[i] << sdk_text_tone_shift);
    }
}

static void toned_caption_in_chosen_row_drops_only_its_tone(ctest_t *test) {
    uint32_t want_toned = sdk_style_caption | sdk_tone_warning << sdk_text_tone_shift;
    put_items("multiple", 2);
    kit_text(&engine, slot_item, "variant", "caption");
    kit_text(&engine, slot_item, "juiTone", "warning");
    jui_engine_frame(&engine);
    uint32_t first = engine.frame.first[kit_node_of(&engine, slot_list)];
    CHECK_EQ_U64(test, text_style_of(first), want_toned);
    kit_click(&engine, 5, item_top(0));
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style_of(first), sdk_style_caption);
    kit_key(&engine, key_space, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 0);
    CHECK_EQ_U64(test, text_style_of(first), want_toned);
}

static void badge_keeps_its_tone_in_chosen_row(ctest_t *test) {
    uint32_t want = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_catalog(&engine, ink_catalog, "https://example.org/ink.json", ink_hash);
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_container(&engine, "/picked", records_value_array);
    kit_data_number(&engine, "/items/0/id", 10);
    kit_typed(&engine, slot_item, ink_catalog, 0);
    kit_component(&engine, slot_list, "root", "List");
    kit_template(&engine, slot_list, slot_item, "/items");
    kit_bound(&engine, slot_list, "juiSelection", "/picked");
    kit_text(&engine, slot_list, "juiSelectionMode", "multiple");
    jui_engine_register(&engine, &ink_package);
    jui_engine_frame(&engine);
    uint32_t first = engine.frame.first[kit_node_of(&engine, slot_list)];
    CHECK_EQ_U64(test, text_style_of(first), want);
    kit_click(&engine, 5, item_top(0));
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK_EQ_U64(test, text_style_of(first), want);
}

static void badge_keeps_its_tone_and_size_under_ink(ctest_t *test) {
    uint32_t want = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift;
    uint32_t child[] = {slot_item};
    uint32_t root[] = {slot_list};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_catalog(&engine, ink_catalog, "https://example.org/ink.json", ink_hash);
    kit_component(&engine, slot_list, "root", "Button");
    kit_text(&engine, slot_list, "variant", "primary");
    kit_child_at(&engine, slot_list, "child", slot_item);
    kit_typed(&engine, slot_item, ink_catalog, 0);
    jui_engine_register(&engine, &ink_package);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style_of(kit_node_of(&engine, slot_item)), want);
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_catalog(&engine, ink_catalog, "https://example.org/ink.json", ink_hash);
    kit_component(&engine, slot_child, "root", "Column");
    kit_children(&engine, slot_child, root, 1);
    kit_typed(&engine, slot_list, ink_catalog, 1);
    kit_children(&engine, slot_list, child, 1);
    kit_typed(&engine, slot_item, ink_catalog, 0);
    jui_engine_register(&engine, &ink_package);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, text_style_of(kit_node_of(&engine, slot_item)), want);
}

CTEST_SUITE("selection",
            { "a_focused_item_above_the_view_costs_no_layout", a_focused_item_above_the_view_costs_no_layout },
            { "a_focused_child_above_the_view_costs_no_layout", a_focused_child_above_the_view_costs_no_layout },
            { "a_scrolled_list_has_its_tab_stop", a_scrolled_list_has_its_tab_stop },
            { "items_announce_their_selection", items_announce_their_selection },
            { "single_mode_keeps_one", single_mode_keeps_one },
            { "selection_writes_stay_out_of_the_undo_history", selection_writes_stay_out_of_the_undo_history },
            { "toned_caption_in_primary_button_takes_its_ink_and_keeps_its_size", toned_caption_in_primary_button_takes_its_ink_and_keeps_its_size },
            { "a_tone_of_its_own_stays_in_a_borderless_button", a_tone_of_its_own_stays_in_a_borderless_button },
            { "every_tone_reaches_words_and_signs_in_a_borderless_button", every_tone_reaches_words_and_signs_in_a_borderless_button },
            { "toned_caption_in_chosen_row_drops_only_its_tone", toned_caption_in_chosen_row_drops_only_its_tone },
            { "badge_keeps_its_tone_in_chosen_row", badge_keeps_its_tone_in_chosen_row },
            { "badge_keeps_its_tone_and_size_under_ink", badge_keeps_its_tone_and_size_under_ink })
