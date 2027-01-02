#include <string.h>

#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_level,
    slot_note,
    slot_across,
    slot_keep,
    slot_drop,
    slot_label,
    slot_table,
    line_total = 30,
    window_width = 400,
    window_height = 300,
    bar_x = 385,
    list_y = 45,
    step_time = 16000,
    rest_time = 600000,
    first_way = 10,
    swipe_way = 60,
    ios_slop = 10,
    swipe_steps = 6,
    profile_total = 2,
    change_total = 4,
    end_rest = 0,
    end_aside,
    end_dragged,
    end_cancel,
    end_deleted,
    end_resized,
    end_total,
    table_catalog = 1,
    table_hash = 0x8007f,
    table_height = 200,
    table_shown = 10,
    table_count = 10000,
    table_start = 5000
};

static const uint32_t profiles[profile_total] = {records_scroll_ios, records_scroll_android};
static const uint64_t changes[change_total] = {60000, 130000, 250000, 380000};
static JuiEngine engine;
static uint32_t rows[line_total];
static uint64_t clock_now;
static uint32_t table_first;

static SdkSize table_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(window_width, table_height) : 0;
}

static void table_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkRows table = {table_first, table_shown, table_count};
    sdk_scroll_rows(node, point, size, &table);
}

static uint32_t table_event(SdkNode node, uint32_t kind, uint32_t argument) {
    (void)node;
    if (kind != sdk_event_rows) {
        return 0;
    }
    table_first = argument;
    return 1;
}

static const SdkComponent table_components[] = {{0, table_measure, table_paint, table_event, 0}};
static const SdkPackage table_package = {.abi_hash = sdk_abi_hash, .catalog_hash = table_hash, .component_count = 1, .components = table_components};

static void tick(uint64_t elapsed) {
    clock_now += elapsed;
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static void finger(uint32_t phase, uint32_t left, uint32_t top) {
    clock_now += step_time;
    kit_touch_at(&engine, phase, (KitPlace){left, top, clock_now});
    jui_engine_frame(&engine);
}

static void mouse(uint32_t left, uint32_t top) {
    clock_now += step_time;
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){left, top, clock_now});
    jui_engine_frame(&engine);
}

static void rows_of(uint32_t slot, uint32_t parent) {
    for (uint32_t i = 0; i < line_total; i++) {
        rows[i] = slot;
    }
    kit_children(&engine, parent, rows, line_total);
}

static void page_screen(uint32_t profile, uint32_t slot) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, window_width, window_height);
    kit_component(&engine, slot_note, "note", "Text");
    kit_text(&engine, slot_note, "text", "note");
    kit_component(&engine, slot_level, "level", "Slider");
    kit_bound(&engine, slot_level, "value", "/level");
    kit_number(&engine, slot_level, "max", 100);
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "name");
    kit_component(&engine, slot_keep, "keep", "Button");
    kit_child_at(&engine, slot_keep, "child", slot_label);
    kit_action(&engine, slot_keep, "opened", "/a");
    kit_component(&engine, slot_drop, "drop", "Button");
    kit_child_at(&engine, slot_drop, "child", slot_label);
    kit_action(&engine, slot_drop, "removed", "/a");
    kit_component(&engine, slot_across, "across", "List");
    kit_text(&engine, slot_across, "direction", "horizontal");
    rows_of(slot_note, slot_across);
    kit_component(&engine, slot_root, "root", "List");
    rows_of(slot, slot_root);
    kit_data_number(&engine, "/level", 10);
    clock_now = 1000000;
    kit_preferences(&engine, records_motion_full, profile);
    tick(0);
}

static void list_in_page(uint32_t profile) {
    page_screen(profile, slot_note);
    rows[0] = slot_level;
    rows[1] = slot_across;
    kit_children(&engine, slot_root, rows, line_total);
    jui_engine_frame(&engine);
}

static uint32_t page_passed(void) {
    return jui_frame_scrolled(&engine, kit_node_of(&engine, slot_root));
}

static uint32_t list_passed(void) {
    return jui_frame_scrolled(&engine, kit_node_of(&engine, slot_across));
}

static JuiThumb thumb_of(uint32_t slot) {
    JuiThumb thumb = {0, 0, 0, 0, 0};
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot));
    bool shown = scroll != 0 && jui_scroll_thumb(&engine, scroll, &thumb);
    (void)shown;
    return thumb;
}

static void drag_and_rest(uint32_t left, uint32_t top, uint32_t aside, uint32_t rise) {
    finger(records_pointer_down, left, top);
    finger(records_pointer_move, left - aside, top - rise);
    tick(120000);
    finger(records_pointer_move, left - aside, top - rise);
    finger(records_pointer_up, left - aside, top - rise);
    jui_engine_outbox_clear(&engine);
}

static void show_page_bar(void) {
    drag_and_rest(200, 200, 0, first_way);
}

static void swipe(uint32_t left, uint32_t top, uint32_t aside, uint32_t rise) {
    finger(records_pointer_down, left, top);
    for (uint32_t i = 1; i <= swipe_steps; i++) {
        finger(records_pointer_move, left - aside * i / swipe_steps, top - rise * i / swipe_steps);
    }
}

static bool sent(const char *word) {
    JuiBytes box = jui_engine_outbox(&engine);
    size_t length = strlen(word);
    for (size_t i = 0; i + length <= box.length; i++) {
        if (memcmp((const char *)box.bytes + i, word, length) == 0) {
            return true;
        }
    }
    return false;
}

static void check_bar_thins(ctest_t *test) {
    CHECK(test, !engine.drag.thumb && !engine.drag.bar_hold);
    tick(rest_time);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, 0);
}

static uint32_t slop_of(uint32_t profile) {
    return profile == records_scroll_ios ? ios_slop : 0;
}

static void across_the_page_bar(ctest_t *test, uint32_t profile, uint32_t rise) {
    list_in_page(profile);
    show_page_bar();
    uint32_t before = page_passed();
    CHECK(test, thumb_of(slot_root).start + thumb_of(slot_root).length > list_y);
    finger(records_pointer_down, bar_x, list_y);
    CHECK(test, engine.drag.bar_wide_share > 0);
    finger(records_pointer_up, bar_x, list_y);
    swipe(bar_x, list_y, swipe_way, rise);
    CHECK_EQ_U64(test, list_passed(), swipe_way - slop_of(profile));
    CHECK_EQ_U64(test, page_passed(), before);
    finger(records_pointer_up, bar_x - swipe_way, list_y - rise);
    check_bar_thins(test);
}

static void a_swipe_across_the_bar_scrolls_the_list_below(ctest_t *test) {
    for (uint32_t i = 0; i < profile_total; i++) {
        across_the_page_bar(test, profiles[i], 0);
        across_the_page_bar(test, profiles[i], 12);
    }
}

static void a_swipe_across_the_bar_in_one_step_scrolls_the_list_below(ctest_t *test) {
    list_in_page(profiles[1]);
    show_page_bar();
    finger(records_pointer_down, bar_x, list_y);
    finger(records_pointer_move, bar_x - swipe_way, list_y + 9);
    CHECK_EQ_U64(test, list_passed(), swipe_way);
    CHECK(test, !engine.drag.thumb);
}

static void a_late_swipe_across_the_bar_scrolls_and_presses_nothing(ctest_t *test) {
    list_in_page(profiles[1]);
    show_page_bar();
    finger(records_pointer_down, bar_x, list_y);
    tick(rest_time);
    finger(records_pointer_move, bar_x - swipe_way, list_y);
    CHECK_EQ_U64(test, list_passed(), swipe_way);
    page_screen(profiles[1], slot_keep);
    show_page_bar();
    uint32_t top = thumb_of(slot_root).start + 20;
    finger(records_pointer_down, bar_x, top);
    tick(rest_time);
    finger(records_pointer_move, bar_x - swipe_way, top);
    CHECK(test, !engine.press.active && !engine.press.armed);
    finger(records_pointer_up, bar_x - swipe_way, top);
    CHECK(test, !sent("opened"));
}

static void a_swipe_up_from_a_lying_bar_scrolls_the_page(ctest_t *test) {
    for (uint32_t i = 0; i < profile_total; i++) {
        list_in_page(profiles[i]);
        drag_and_rest(200, list_y, 30, 0);
        uint32_t before = list_passed();
        JuiThumb thumb = thumb_of(slot_across);
        CHECK(test, before > 0 && thumb.length > 0);
        swipe(thumb.start + 20, thumb.edge, 0, thumb.edge);
        CHECK_EQ_U64(test, page_passed(), thumb.edge - slop_of(profiles[i]));
        CHECK_EQ_U64(test, list_passed(), before);
        finger(records_pointer_up, thumb.start + 20, 0);
        check_bar_thins(test);
    }
}

static void a_swipe_along_a_lying_bar_has_it(ctest_t *test) {
    list_in_page(profiles[0]);
    drag_and_rest(200, list_y, 30, 0);
    JuiThumb thumb = thumb_of(slot_across);
    finger(records_pointer_down, thumb.start + 20, thumb.edge);
    finger(records_pointer_move, window_width - 1, thumb.edge + 12);
    CHECK(test, engine.drag.thumb && !engine.press.captured);
    CHECK_EQ_U64(test, list_passed(), jui_scroll_limit(jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot_across))));
}

static uint32_t top_of_target(void) {
    uint32_t top = thumb_of(slot_root).start + 5;
    while (top < window_height && jui_engine_target_at(&engine, sdk_point(bar_x, top)) == jui_row_none) {
        top++;
    }
    return top + 4;
}

static void a_swipe_across_the_bar_takes_the_slider_below(ctest_t *test) {
    for (uint32_t i = 0; i < profile_total; i++) {
        page_screen(profiles[i], slot_level);
        show_page_bar();
        uint32_t before = page_passed();
        swipe(bar_x, top_of_target(), swipe_way, 0);
        CHECK(test, engine.press.captured && !engine.drag.thumb);
        CHECK_EQ_U64(test, page_passed(), before);
    }
}

static void finish(uint32_t end, uint32_t top) {
    if (end == end_aside) {
        finger(records_pointer_move, bar_x - 35, top);
    } else if (end == end_dragged) {
        finger(records_pointer_move, bar_x, top + 40);
    } else if (end == end_deleted) {
        kit_delete(&engine);
    } else if (end == end_resized) {
        kit_viewport(&engine, window_width / 2, window_height / 2);
    }
    tick(rest_time);
    finger(end == end_cancel ? records_pointer_cancel : records_pointer_up, bar_x, top);
}

static void check_let_go(ctest_t *test) {
    CHECK(test, !engine.drag.thumb && !engine.drag.pressed && !engine.drag.undecided);
    uint32_t root = engine.frame.nodes > 0 ? kit_node_of(&engine, slot_root) : jui_row_none;
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, root != jui_row_none ? sdk_held(root) : 0, 0);
    uint32_t before = root != jui_row_none ? page_passed() : 0;
    mouse(100, 140);
    mouse(100, 90);
    mouse(100, 40);
    CHECK_EQ_U64(test, root != jui_row_none ? page_passed() : 0, before);
    CHECK(test, !engine.drag.dragging);
}

static void nothing_is_held_when_the_finger_has_gone(ctest_t *test) {
    for (uint32_t i = 0; i < profile_total * end_total; i++) {
        page_screen(profiles[i % profile_total], slot_keep);
        show_page_bar();
        uint32_t top = thumb_of(slot_root).start + 20;
        finger(records_pointer_down, bar_x, top);
        CHECK(test, engine.drag.thumb);
        finish(i / profile_total, top);
        check_let_go(test);
    }
}

static void tap_a_row(uint32_t profile, uint64_t later, uint32_t slot) {
    page_screen(profile, slot_keep);
    show_page_bar();
    uint32_t top = top_of_target();
    finger(records_pointer_down, bar_x, top);
    tick(step_time);
    rows_of(slot, slot_root);
    jui_engine_frame(&engine);
    tick(later);
    finger(records_pointer_up, bar_x, top);
}

static void a_tap_acts_on_what_the_finger_came_down_on(ctest_t *test) {
    for (uint32_t i = 0; i < profile_total * change_total; i++) {
        tap_a_row(profiles[i % profile_total], changes[i / profile_total], slot_keep);
        CHECK(test, sent("opened"));
        tap_a_row(profiles[i % profile_total], changes[i / profile_total], slot_drop);
        CHECK(test, !sent("removed") && !sent("opened"));
    }
}

static void the_host_gives_the_bar_its_own_way_only(ctest_t *test) {
    page_screen(profiles[1], slot_note);
    show_page_bar();
    uint32_t top = thumb_of(slot_root).start + 20;
    finger(records_pointer_down, bar_x, top);
    CHECK_EQ_U64(test, jui_engine_ways(&engine), jui_way_up | jui_way_down);
    finger(records_pointer_move, bar_x, top + 20);
    CHECK_EQ_U64(test, jui_engine_ways(&engine), jui_ways_all);
}

static void a_lost_lift_thins_the_bar_on_the_next_tap(ctest_t *test) {
    for (uint32_t i = 0; i < profile_total; i++) {
        page_screen(profiles[i], slot_note);
        show_page_bar();
        uint32_t top = thumb_of(slot_root).start + 20;
        finger(records_pointer_down, bar_x, top);
        tick(rest_time);
        CHECK_EQ_U64(test, engine.drag.bar_wide_share, jui_motion_full);
        finger(records_pointer_down, 100, 150);
        finger(records_pointer_up, 100, 150);
        check_bar_thins(test);
    }
}

static void table_in_page(uint32_t profile) {
    table_first = table_start;
    page_screen(profile, slot_note);
    kit_catalog(&engine, table_catalog, "https://example.org/table.json", table_hash);
    kit_typed(&engine, slot_table, table_catalog, 0);
    rows[0] = slot_table;
    kit_children(&engine, slot_root, rows, line_total);
    uint32_t registered = jui_engine_register(&engine, &table_package);
    (void)registered;
    jui_engine_frame(&engine);
    drag_and_rest(200, 250, 0, first_way);
}

static void a_table_below_a_gone_bar_does_not_jump(ctest_t *test) {
    for (uint32_t i = 0; i < profile_total; i++) {
        table_in_page(profiles[i]);
        uint32_t top = thumb_of(slot_root).start + 20;
        finger(records_pointer_down, bar_x, top);
        CHECK(test, engine.drag.thumb && engine.drag.undecided && engine.drag.pressed);
        CHECK_EQ_U64(test, engine.drag.bar.row, engine.frame.row[kit_node_of(&engine, slot_root)]);
        CHECK_EQ_U64(test, engine.drag.place.row, engine.frame.row[kit_node_of(&engine, slot_table)]);
        kit_component(&engine, slot_root, "root", "Column");
        kit_children(&engine, slot_root, rows, 1);
        jui_engine_frame(&engine);
        finger(records_pointer_move, bar_x, top - 9);
        CHECK_EQ_U64(test, table_first, table_start);
        CHECK(test, engine.drag.last != UINT32_MAX);
        finger(records_pointer_up, bar_x, top - 9);
    }
}

CTEST_SUITE("bar_across",
            { "a_swipe_across_the_bar_scrolls_the_list_below", a_swipe_across_the_bar_scrolls_the_list_below },
            { "a_swipe_across_the_bar_in_one_step_scrolls_the_list_below", a_swipe_across_the_bar_in_one_step_scrolls_the_list_below },
            { "a_late_swipe_across_the_bar_scrolls_and_presses_nothing", a_late_swipe_across_the_bar_scrolls_and_presses_nothing },
            { "a_swipe_up_from_a_lying_bar_scrolls_the_page", a_swipe_up_from_a_lying_bar_scrolls_the_page },
            { "a_swipe_along_a_lying_bar_has_it", a_swipe_along_a_lying_bar_has_it },
            { "a_swipe_across_the_bar_takes_the_slider_below", a_swipe_across_the_bar_takes_the_slider_below },
            { "nothing_is_held_when_the_finger_has_gone", nothing_is_held_when_the_finger_has_gone },
            { "a_tap_acts_on_what_the_finger_came_down_on", a_tap_acts_on_what_the_finger_came_down_on },
            { "the_host_gives_the_bar_its_own_way_only", the_host_gives_the_bar_its_own_way_only },
            { "a_lost_lift_thins_the_bar_on_the_next_tap", a_lost_lift_thins_the_bar_on_the_next_tap },
            { "a_table_below_a_gone_bar_does_not_jump", a_table_below_a_gone_bar_does_not_jump })
