#include <stdio.h>
#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_list,
    slot_item,
    slot_other,
    probe_catalog = 1,
    probe_hash = 0x51d0,
    probe_width = 120,
    probe_height = 40,
    probe_inset = 12,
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

static void buttons_screen(uint32_t scroll) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
    kit_preferences(&engine, records_motion_full, scroll);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_component(&engine, slot_item, "item", "Button");
    kit_children(&engine, slot_item, &slot_other_child, 1);
    kit_action(&engine, slot_item, "go", "/total");
    kit_component(&engine, slot_other, "other", "Text");
    kit_text(&engine, slot_other, "text", "Go");
    kit_data_container(&engine, "/rows", records_value_array);
    kit_data_length(&engine, "/rows", 100);
    kit_tick(&engine, 1);
    jui_engine_frame(&engine);
}

static uint32_t hovered_item(void) {
    jui_engine_frame(&engine);
    return engine.focus.hover_row == jui_row_none ? jui_row_none : engine.focus.hover_item;
}

static bool hover_is_under(uint32_t left, uint32_t top) {
    uint32_t seen = hovered_item();
    uint64_t drawn = engine.frame.digest;
    kit_pointer(&engine, records_pointer_move, left, top);
    return seen != jui_row_none && hovered_item() == seen && engine.frame.digest == drawn;
}

static bool only_rest_hovers(uint64_t since) {
    kit_tick(&engine, since + jui_hover_rest_us - 1);
    bool early = hovered_item() != jui_row_none;
    kit_tick(&engine, since + jui_hover_rest_us);
    return !early && hover_is_under(50, 10);
}

static void a_wheel_step_hovers_the_row_that_comes_under_the_pointer(ctest_t *test) {
    buttons_screen(records_scroll_desktop);
    kit_pointer(&engine, records_pointer_move, 50, 10);
    uint32_t before = hovered_item();
    CHECK(test, before != jui_row_none);
    uint64_t since = engine.clock;
    kit_scroll(&engine, 50, 10, 120);
    CHECK_EQ_U64(test, hovered_item(), jui_row_none);
    CHECK(test, jui_engine_wake_at(&engine) <= since + jui_hover_rest_us);
    CHECK(test, only_rest_hovers(since));
    CHECK(test, engine.focus.hover_item != before);
}

static bool hover_eases(void) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool hovered = draw->kind == jui_draw_rect && (draw->style & (uint32_t)sdk_variant_hover << sdk_variant_shift) != 0;
        if (hovered && frame->item[draw->node] == engine.focus.hover_item) {
            return (draw->text_length & jui_motion_mask) != 0 && (draw->text_length & jui_motion_mask) < jui_motion_full;
        }
    }
    return false;
}

static void wheel_then_rest(uint32_t motion, bool tree_changes) {
    buttons_screen(records_scroll_desktop);
    kit_preferences(&engine, motion, records_scroll_desktop);
    kit_pointer(&engine, records_pointer_move, 50, 10);
    jui_engine_frame(&engine);
    kit_tick(&engine, 1000000);
    jui_engine_frame(&engine);
    kit_scroll(&engine, 50, 10, 120);
    jui_engine_frame(&engine);
    if (tree_changes) {
        kit_text(&engine, slot_other, "text", "On");
    }
    kit_tick(&engine, 1000000 + jui_hover_rest_us);
    jui_engine_frame(&engine);
}

static void a_hover_that_returns_eases_from_the_shown_picture(ctest_t *test) {
    wheel_then_rest(records_motion_full, false);
    CHECK(test, engine.focus.hover_row != jui_row_none);
    CHECK(test, hover_eases());
    CHECK(test, jui_engine_animating(&engine));
    kit_tick(&engine, 2000000);
    jui_engine_frame(&engine);
    CHECK(test, engine.focus.hover_row != jui_row_none);
    CHECK(test, !hover_eases());
    CHECK(test, !jui_engine_animating(&engine));
}

static void a_hover_that_returns_with_reduced_motion_stands_at_once(ctest_t *test) {
    wheel_then_rest(records_motion_reduced, false);
    CHECK(test, engine.focus.hover_row != jui_row_none);
    CHECK(test, !hover_eases());
    CHECK(test, !engine.frame.ways.moving);
}

static void a_hover_that_returns_to_a_changed_tree_does_not_ease(ctest_t *test) {
    wheel_then_rest(records_motion_full, true);
    CHECK(test, hover_is_under(50, 10));
    CHECK(test, !hover_eases());
}

static void a_left_pointer_is_not_hovered_again(ctest_t *test) {
    buttons_screen(records_scroll_desktop);
    kit_pointer(&engine, records_pointer_move, 50, 10);
    kit_pointer(&engine, records_pointer_cancel, 0, 0);
    kit_scroll(&engine, 50, 10, 120);
    CHECK_EQ_U64(test, hovered_item(), jui_row_none);
}

static void a_glide_after_a_touch_hovers_nothing(ctest_t *test) {
    buttons_screen(records_scroll_android);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 150, 1000000});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 120, 1008000});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 80, 1016000});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 80, 1016000});
    jui_engine_frame(&engine);
    CHECK(test, engine.drag.gliding);
    kit_tick(&engine, 1040000);
    CHECK_EQ_U64(test, hovered_item(), jui_row_none);
}

static void a_glide_under_a_resting_mouse_hovers_once_it_is_over(ctest_t *test) {
    buttons_screen(records_scroll_android);
    kit_pointer(&engine, records_pointer_move, 50, 80);
    uint32_t before = hovered_item();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 80, 1000000});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 40, 1008000});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 10, 1016000});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 10, 1016000});
    CHECK(test, engine.drag.gliding);
    uint64_t time = 1016000;
    while (engine.drag.gliding && time < 9000000) {
        time += 16000;
        kit_tick(&engine, time);
        CHECK_EQ_U64(test, hovered_item(), jui_row_none);
    }
    CHECK(test, only_rest_hovers(time));
    CHECK(test, engine.focus.hover_item != before);
}

static uint32_t offset_now(void) {
    jui_engine_frame(&engine);
    return engine.frame.scrolls[0].offset;
}

static void full_buttons_screen(uint32_t scroll) {
    static char path[32];
    buttons_screen(scroll);
    for (uint32_t i = 0; i < 100; i++) {
        snprintf(path, sizeof path, "/rows/%u", i);
        kit_data_text(&engine, path, "Row");
    }
    jui_engine_frame(&engine);
    jui_engine_outbox_clear(&engine);
}

static void tap_at(uint64_t time) {
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 100, time});
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 100, time + 50000});
    jui_engine_frame(&engine);
}

static uint64_t swipe_and_catch(uint32_t scroll, uint32_t from, uint32_t onto) {
    full_buttons_screen(scroll);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, from, 1000000});
    kit_touch_at(&engine, records_pointer_move, (KitPlace){50, onto, 1016000});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, onto, 1016000});
    kit_tick(&engine, 1048000);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 100, 1048000});
    jui_engine_frame(&engine);
    kit_tick(&engine, 1100000);
    return 1100000;
}

static void a_finger_that_catches_a_glide_and_lifts_does_nothing_else(ctest_t *test) {
    static const uint32_t profiles[] = {records_scroll_ios, records_scroll_android};
    for (uint32_t i = 0; i < 2; i++) {
        uint64_t time = swipe_and_catch(profiles[i], i == 0 ? 160 : 150, 100);
        uint32_t caught = offset_now();
        CHECK(test, caught > 0);
        kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 100, time});
        kit_tick(&engine, time + 1000000);
        CHECK_EQ_U64(test, offset_now(), caught);
        CHECK_EQ_U64(test, outbox_actions(), 0);
        tap_at(time + 2000000);
        CHECK_EQ_U64(test, outbox_actions(), 1);
    }
}

static void a_finger_that_catches_the_bounce_and_lifts_lets_it_go_on(ctest_t *test) {
    uint64_t time = swipe_and_catch(records_scroll_ios, 20, 190);
    int32_t caught = engine.drag.over;
    CHECK(test, caught < 0);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 100, time});
    CHECK(test, engine.drag.springing);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, (uint64_t)caught);
    for (uint32_t i = 0; i < 100; i++) {
        time += 16000;
        kit_tick(&engine, time);
    }
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, offset_now(), 0);
    CHECK_EQ_U64(test, outbox_actions(), 0);
}

static void a_held_button_waits_for_the_release(ctest_t *test) {
    buttons_screen(records_scroll_desktop);
    kit_pointer(&engine, records_pointer_move, 50, 10);
    uint32_t before = hovered_item();
    kit_pointer(&engine, records_pointer_down, 50, 10);
    kit_scroll(&engine, 50, 10, 120);
    CHECK_EQ_U64(test, hovered_item(), before);
    kit_pointer(&engine, records_pointer_up, 50, 10);
    CHECK(test, hover_is_under(50, 10));
}

static uint32_t pressed_at;

static SdkSize probe_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(probe_width, probe_height) : 0;
}

static void probe_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkPoint inner = sdk_point(sdk_left(point) + probe_inset, sdk_top(point));
    sdk_focus(node, inner, sdk_size(sdk_width(size) - probe_inset, sdk_height(size)));
}

static uint32_t probe_event(SdkNode node, uint32_t kind, uint32_t argument) {
    pressed_at = node != sdk_node_none && kind == sdk_event_press ? argument : pressed_at;
    return 1;
}

static const SdkComponent probe_components[] = {{0, probe_measure, probe_paint, probe_event, 0}};
static const SdkPackage probe_package = {
    .abi_hash = sdk_abi_hash, .catalog_hash = probe_hash, .component_count = 1, .components = probe_components};

static void probe_screen(void) {
    static const uint32_t children[] = {slot_item, slot_other};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, probe_catalog, "https://example.org/probe.json", probe_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_typed(&engine, slot_item, probe_catalog, 0);
    kit_typed(&engine, slot_other, probe_catalog, 0);
    (void)jui_engine_register(&engine, &probe_package);
    jui_engine_frame(&engine);
    pressed_at = sdk_hover_none;
}

static SdkPoint hover_of(uint32_t slot) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    return sdk_hover_point(kit_node_of(&engine, slot));
}

static void the_hover_point_is_the_argument_of_a_press_there(ctest_t *test) {
    probe_screen();
    CHECK_EQ_U64(test, hover_of(slot_item), sdk_hover_none);
    kit_pointer(&engine, records_pointer_move, 50, 20);
    CHECK_EQ_U64(test, hover_of(slot_item), sdk_point(50 - probe_inset, 20));
    CHECK_EQ_U64(test, hover_of(slot_other), sdk_hover_none);
    kit_pointer(&engine, records_pointer_down, 50, 20);
    CHECK_EQ_U64(test, pressed_at, hover_of(slot_item));
    kit_pointer(&engine, records_pointer_up, 50, 20);
    kit_pointer(&engine, records_pointer_move, 5, 20);
    CHECK_EQ_U64(test, hover_of(slot_item), sdk_hover_none);
}

static void a_leave_or_a_key_ends_the_hover_point(ctest_t *test) {
    probe_screen();
    kit_pointer(&engine, records_pointer_move, 50, 20);
    kit_pointer(&engine, records_pointer_cancel, 0, 0);
    CHECK_EQ_U64(test, hover_of(slot_item), sdk_hover_none);
    kit_pointer(&engine, records_pointer_move, 50, 20);
    kit_key(&engine, key_escape, 0);
    CHECK_EQ_U64(test, hover_of(slot_item), sdk_hover_none);
    CHECK_EQ_U64(test, sdk_hovered(kit_node_of(&engine, slot_item)), 1);
    kit_pointer(&engine, records_pointer_move, 60, 20);
    CHECK_EQ_U64(test, hover_of(slot_item), sdk_point(60 - probe_inset, 20));
}

static void a_tap_between_frames_shows_its_press_for_one_frame(ctest_t *test) {
    button_screen();
    kit_click(&engine, 10, 10);
    CHECK(test, !engine.press.active);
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
            { "a_wheel_step_hovers_the_row_that_comes_under_the_pointer", a_wheel_step_hovers_the_row_that_comes_under_the_pointer },
            { "a_hover_that_returns_eases_from_the_shown_picture", a_hover_that_returns_eases_from_the_shown_picture },
            { "a_hover_that_returns_with_reduced_motion_stands_at_once", a_hover_that_returns_with_reduced_motion_stands_at_once },
            { "a_hover_that_returns_to_a_changed_tree_does_not_ease", a_hover_that_returns_to_a_changed_tree_does_not_ease },
            { "a_left_pointer_is_not_hovered_again", a_left_pointer_is_not_hovered_again },
            { "a_glide_after_a_touch_hovers_nothing", a_glide_after_a_touch_hovers_nothing },
            { "a_glide_under_a_resting_mouse_hovers_once_it_is_over", a_glide_under_a_resting_mouse_hovers_once_it_is_over },
            { "a_finger_that_catches_a_glide_and_lifts_does_nothing_else", a_finger_that_catches_a_glide_and_lifts_does_nothing_else },
            { "a_finger_that_catches_the_bounce_and_lifts_lets_it_go_on", a_finger_that_catches_the_bounce_and_lifts_lets_it_go_on },
            { "a_held_button_waits_for_the_release", a_held_button_waits_for_the_release },
            { "the_hover_point_is_the_argument_of_a_press_there", the_hover_point_is_the_argument_of_a_press_there },
            { "a_leave_or_a_key_ends_the_hover_point", a_leave_or_a_key_ends_the_hover_point },
            { "items_flip_and_pick_in_an_owner_list", items_flip_and_pick_in_an_owner_list },
            { "modifiers_of_the_last_key_are_read", modifiers_of_the_last_key_are_read },
            { "escape_with_nothing_focused_goes_to_the_escape_target", escape_with_nothing_focused_goes_to_the_escape_target },
            { "a_package_reports_its_visible_range_once", a_package_reports_its_visible_range_once },
            { "a_tap_between_frames_shows_its_press_for_one_frame", a_tap_between_frames_shows_its_press_for_one_frame },
            { "elapsed_time_counts_from_a_start_in_the_data", elapsed_time_counts_from_a_start_in_the_data },
            { "elapsed_time_needs_a_number_on_a_node", elapsed_time_needs_a_number_on_a_node })
