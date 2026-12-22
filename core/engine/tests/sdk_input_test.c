#include <string.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_list,
    slot_item,
    slot_other,
    key_a = 'a',
    key_escape = records_key_named_base + 4
};

static const uint32_t slot_other_child = slot_other;

static JuiEngine engine;

static void screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_list, slot_item, slot_other};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 3);
    kit_component(&engine, slot_list, "list", "Slider");
    kit_bound(&engine, slot_list, "min", "/chosen");
    kit_component(&engine, slot_item, "item", "Text");
    kit_text(&engine, slot_item, "text", "red");
    kit_component(&engine, slot_other, "other", "Text");
    kit_text(&engine, slot_other, "text", "blue");
    kit_data_container(&engine, "/chosen", records_value_array);
    kit_data_container(&engine, "/rows", records_value_array);
    kit_data_length(&engine, "/rows", 100);
    kit_data_text(&engine, "/rows/0", "first");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static void items_flip_and_pick_in_an_owner_list(ctest_t *test) {
    screen();
    uint32_t owner = kit_node_of(&engine, slot_list);
    uint32_t red = kit_node_of(&engine, slot_item);
    uint32_t blue = kit_node_of(&engine, slot_other);
    sdk_list_flip(red, owner, jui_basic_slider_min, jui_basic_text_text);
    sdk_list_flip(blue, owner, jui_basic_slider_min, jui_basic_text_text);
    CHECK_EQ_U64(test, sdk_option_count(owner, jui_basic_slider_min), 2);
    CHECK_EQ_U64(test, sdk_list_has(red, owner, jui_basic_slider_min, jui_basic_text_text), 1);
    sdk_list_flip(red, owner, jui_basic_slider_min, jui_basic_text_text);
    CHECK_EQ_U64(test, sdk_list_has(red, owner, jui_basic_slider_min, jui_basic_text_text), 0);
    CHECK_EQ_U64(test, sdk_list_has(blue, owner, jui_basic_slider_min, jui_basic_text_text), 1);
    sdk_list_pick(red, owner, jui_basic_slider_min, jui_basic_text_text);
    CHECK_EQ_U64(test, sdk_option_count(owner, jui_basic_slider_min), 1);
    CHECK_EQ_U64(test, sdk_list_has(red, owner, jui_basic_slider_min, jui_basic_text_text), 1);
    CHECK_EQ_U64(test, sdk_list_has(blue, owner, jui_basic_slider_min, jui_basic_text_text), 0);
}

static void modifiers_of_the_last_key_are_read(ctest_t *test) {
    screen();
    kit_key(&engine, key_a, records_modifier_shift | records_modifier_control);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_modifiers(), sdk_modifier_shift | sdk_modifier_control | sdk_modifier_primary);
    kit_key(&engine, key_a, records_modifier_alt);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_modifiers(), sdk_modifier_alt);
}

static void escape_with_nothing_focused_goes_to_the_escape_target(ctest_t *test) {
    screen();
    uint32_t owner = kit_node_of(&engine, slot_list);
    CHECK_EQ_U64(test, engine.frame.escape_node, jui_row_none);
    sdk_escape_target(owner);
    CHECK_EQ_U64(test, engine.frame.escape_node, owner);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.escape_node, jui_row_none);
}

static uint32_t outbox_actions(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t count = 0;
    for (uint32_t offset = 0; offset + records_header_bytes <= outbox.length;) {
        RecordsHeader header;
        memcpy(&header, outbox.bytes + offset, sizeof header);
        count += header.kind == records_kind_action ? 1 : 0;
        offset += header.length > 0 ? header.length : outbox.length;
    }
    return count;
}

static void a_package_reports_its_visible_range_once(ctest_t *test) {
    screen();
    uint32_t owner = kit_node_of(&engine, slot_list);
    jui_engine_outbox_clear(&engine);
    kit_bound(&engine, slot_list, "min", "/rows");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    sdk_visible_range(owner, jui_basic_slider_min, 0, 10);
    CHECK_EQ_U64(test, outbox_actions(), 1);
    sdk_visible_range(owner, jui_basic_slider_min, 0, 10);
    CHECK_EQ_U64(test, outbox_actions(), 1);
    sdk_visible_range(owner, jui_basic_slider_min, 0, 1);
    CHECK_EQ_U64(test, outbox_actions(), 1);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void button_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_item};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_item, "item", "Button");
    kit_children(&engine, slot_item, &slot_other_child, 1);
    kit_action(&engine, slot_item, "go", "/total");
    kit_component(&engine, slot_other, "other", "Text");
    kit_text(&engine, slot_other, "text", "Go");
    jui_engine_frame(&engine);
}

static uint32_t drawn_pressed(void) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    return sdk_pressed(kit_node_of(&engine, slot_item));
}

static void a_tap_between_frames_shows_its_press_for_one_frame(ctest_t *test) {
    button_screen();
    kit_click(&engine, 10, 10);
    CHECK(test, engine.focus.pressed_row == jui_row_none);
    CHECK_EQ_U64(test, drawn_pressed(), 1);
    CHECK(test, jui_engine_animating(&engine));
    CHECK_EQ_U64(test, drawn_pressed(), 0);
    kit_pointer(&engine, records_pointer_down, 10, 10);
    CHECK_EQ_U64(test, drawn_pressed(), 1);
    kit_pointer(&engine, records_pointer_up, 10, 10);
    CHECK_EQ_U64(test, drawn_pressed(), 0);
}

static uint32_t elapsed_at(double start, uint64_t wall) {
    kit_data_number(&engine, "/start", start);
    kit_frame(&engine, wall);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    return sdk_elapsed_ms(kit_node_of(&engine, slot_item), jui_basic_text_text);
}

static void elapsed_time_counts_from_a_start_in_the_data(ctest_t *test) {
    uint64_t wall = 1766000000000ULL;
    screen();
    kit_bound(&engine, slot_item, "text", "/start");
    CHECK_EQ_U64(test, elapsed_at(1765999875000.0, wall), 125000);
    CHECK_EQ_U64(test, elapsed_at(1765999875000.5, wall), 125000);
    CHECK_EQ_U64(test, elapsed_at(1766000000000.0, wall), 0);
    CHECK_EQ_U64(test, elapsed_at(1766000000001.0, wall), 0);
    CHECK_EQ_U64(test, elapsed_at(1761705032706.0, wall), 4294967294u);
    CHECK_EQ_U64(test, elapsed_at(1.0, wall), UINT32_MAX);
    CHECK_EQ_U64(test, elapsed_at(0.0, wall), 0);
    CHECK_EQ_U64(test, elapsed_at(-5000.0, wall), 0);
    CHECK_EQ_U64(test, elapsed_at(1765999875000.0, 0), 0);
}

static void elapsed_time_needs_a_number_on_a_node(ctest_t *test) {
    screen();
    kit_frame(&engine, 1766000000000ULL);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t item = kit_node_of(&engine, slot_item);
    CHECK_EQ_U64(test, sdk_elapsed_ms(item, jui_basic_text_text), 0);
    CHECK_EQ_U64(test, sdk_elapsed_ms(item, jui_basic_text_variant), 0);
    CHECK_EQ_U64(test, sdk_elapsed_ms(sdk_node_none, jui_basic_text_text), 0);
}

CTEST_SUITE("sdk_input",
            { "items_flip_and_pick_in_an_owner_list", items_flip_and_pick_in_an_owner_list },
            { "modifiers_of_the_last_key_are_read", modifiers_of_the_last_key_are_read },
            { "escape_with_nothing_focused_goes_to_the_escape_target", escape_with_nothing_focused_goes_to_the_escape_target },
            { "a_package_reports_its_visible_range_once", a_package_reports_its_visible_range_once },
            { "a_tap_between_frames_shows_its_press_for_one_frame", a_tap_between_frames_shows_its_press_for_one_frame },
            { "elapsed_time_counts_from_a_start_in_the_data", elapsed_time_counts_from_a_start_in_the_data },
            { "elapsed_time_needs_a_number_on_a_node", elapsed_time_needs_a_number_on_a_node })
