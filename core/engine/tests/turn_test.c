#include <stdio.h>
#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/scroll.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { text_total = 20, slot_root = text_total, field = 7, name_bytes = 8, turn_catalog = 1, turn_hash = 0x5eed0009, editor_height = 40 };
enum { short_side = 200, long_side = 500, wheel = 300, far_away = 100000, fling_step_us = 16000, finger_top = 400, narrower = 60, most_lines = 32 };

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static void hold_of(JuiEngine *target, uint32_t width, uint32_t height) {
    (void)kit_viewport(target, width, height);
    jui_engine_frame(target);
}

static void hold(uint32_t width, uint32_t height) {
    hold_of(&engine, width, height);
}

static void page(JuiEngine *target) {
    uint32_t slots[text_total];
    jui_engine_init(target);
    kit_create(target);
    for (uint32_t i = 0; i < text_total; i++) {
        char name[name_bytes];
        snprintf(name, sizeof name, "t%u", i);
        kit_component(target, i, name, "Text");
        kit_text(target, i, "text", "Words enough for more lines on the short side of a phone than on its long side");
        slots[i] = i;
    }
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, slots, text_total);
    hold_of(target, short_side, long_side);
}

static void start(void) {
    page(&engine);
}

static void scroll(int32_t delta) {
    (void)kit_scroll(&engine, 1, 1, delta);
    jui_engine_frame(&engine);
}

static uint32_t offset(void) {
    return engine.frame.scrolls[0].offset;
}

static int64_t height_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    return (int64_t)sdk_top(engine.frame.point[node]) - jui_frame_content_shift(&engine.frame, node).down;
}

static uint32_t first_seen(void) {
    uint32_t slot = 0;
    while (slot < slot_root && height_of(slot) < 0) {
        slot++;
    }
    return slot;
}

static void a_turned_page_keeps_its_first_part_in_sight(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t part = first_seen();
    int64_t before = height_of(part);
    hold(long_side, short_side);
    CHECK_EQ_U64(test, (uint64_t)height_of(part), (uint64_t)before);
}

static void turned_there_and_back_the_page_stands_where_it_stood(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t before = offset();
    CHECK(test, before > 0);
    for (uint32_t i = 0; i < 3; i++) {
        hold(long_side, short_side);
        hold(short_side, long_side);
        CHECK_EQ_U64(test, offset(), before);
    }
}

static void at_the_end_it_comes_back_to_the_end(ctest_t *test) {
    start();
    scroll(far_away);
    uint32_t before = offset();
    hold(long_side, short_side);
    hold(short_side, long_side);
    CHECK_EQ_U64(test, offset(), before);
}

static void what_a_person_scrolls_after_the_turn_stays(ctest_t *test) {
    start();
    scroll(wheel);
    hold(long_side, short_side);
    uint32_t turned = offset();
    scroll(wheel);
    CHECK_EQ_U64(test, offset(), turned + wheel);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, offset(), turned + wheel);
}

static void a_page_at_its_top_stays_there(ctest_t *test) {
    start();
    hold(long_side, short_side);
    CHECK_EQ_U64(test, offset(), 0);
    hold(short_side, long_side);
    CHECK_EQ_U64(test, offset(), 0);
}

static void a_change_of_the_height_alone_keeps_nothing(ctest_t *test) {
    start();
    scroll(far_away);
    hold(short_side, long_side * 2);
    uint32_t shorter = offset();
    hold(short_side, long_side);
    CHECK_EQ_U64(test, offset(), shorter);
    CHECK_EQ_U64(test, jui_frame_anchor(&engine, engine.frame.scrolls[0].node)->key, 0);
}

static void a_part_that_is_gone_is_not_waited_for(ctest_t *test) {
    start();
    scroll(wheel);
    hold(long_side, short_side);
    uint32_t turned = offset();
    uint32_t slots[text_total] = {0};
    kit_children(&engine, slot_root, slots, text_total);
    hold(short_side, long_side);
    CHECK_EQ_U64(test, offset(), turned);
}

static void the_focused_field_in_sight_stays_in_sight(ctest_t *test) {
    start();
    kit_component(&engine, field, "field", "CheckBox");
    kit_text(&engine, field, "label", "Paid");
    scroll(wheel);
    int64_t before = height_of(field);
    CHECK(test, before > short_side && before < long_side);
    kit_click(&engine, 10, jui_unsigned_part(before + 10));
    uint32_t stood = offset();
    hold(long_side, short_side);
    CHECK(test, height_of(field) >= 0 && height_of(field) < short_side);
    hold(short_side, long_side);
    CHECK_EQ_U64(test, offset(), stood);
}

static void say(uint32_t slot, const char *text) {
    kit_text(&engine, slot, "text", text);
}

static const char longer[] = "Words enough for more lines on the short side of a phone than on its long side, and then as many again";

static void what_is_read_stays_when_a_text_above_gets_longer(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t read = first_seen();
    int64_t before = height_of(read);
    uint32_t stood = offset();
    say(0, longer);
    jui_engine_frame(&engine);
    CHECK(test, offset() > stood);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)before);
    say(0, "Short");
    jui_engine_frame(&engine);
    CHECK(test, offset() < stood);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)before);
    say(text_total - 1, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)before);
}

static void a_page_at_its_top_shows_what_gets_longer(ctest_t *test) {
    start();
    say(0, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, offset(), 0);
}

static void a_step_of_the_wheel_with_the_change_counts(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t read = first_seen();
    int64_t before = height_of(read);
    say(0, longer);
    scroll(short_side);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)(before - short_side));
}

static void what_a_finger_scrolls_after_the_change_stays(ctest_t *test) {
    start();
    scroll(wheel);
    say(0, longer);
    jui_engine_frame(&engine);
    uint32_t kept = offset();
    kit_pointer(&engine, records_pointer_down, 100, 400);
    kit_pointer(&engine, records_pointer_move, 100, 300);
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_move, 100, 250);
    jui_engine_frame(&engine);
    uint32_t stood = offset();
    CHECK(test, stood > kept);
    hold(long_side, short_side);
    hold(short_side, long_side);
    CHECK_EQ_U64(test, offset(), stood);
}

static void a_finger_goes_on_from_the_place_kept(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t read = first_seen();
    kit_pointer(&engine, records_pointer_down, 100, 400);
    kit_pointer(&engine, records_pointer_move, 100, 300);
    jui_engine_frame(&engine);
    int64_t before = height_of(read);
    say(0, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)before);
    kit_pointer(&engine, records_pointer_move, 100, 290);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)(before - 10));
}

static void what_a_person_scrolls_after_the_change_stays(ctest_t *test) {
    start();
    scroll(wheel);
    say(0, longer);
    jui_engine_frame(&engine);
    scroll(wheel);
    uint32_t stood = offset();
    hold(long_side, short_side);
    hold(short_side, long_side);
    CHECK_EQ_U64(test, offset(), stood);
}

static uint32_t seen_at(uint32_t top) {
    uint32_t slot = 0;
    while (slot + 1 < slot_root && height_of(slot + 1) <= top) {
        slot++;
    }
    return slot;
}

static void what_a_finger_is_on_stays(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t held = seen_at(finger_top);
    int64_t before = height_of(held);
    CHECK(test, first_seen() < held - 1);
    kit_pointer(&engine, records_pointer_down, 100, finger_top);
    say(held - 1, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(held), (uint64_t)before);
    say(held - 1, "Short");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(held), (uint64_t)before);
    kit_pointer(&engine, records_pointer_up, 100, finger_top);
    uint32_t read = first_seen();
    before = height_of(read);
    say(held, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)before);
}

static void it_is_followed_no_further_than_the_window(ctest_t *test) {
    static const char line[] = "Words that fill a whole line ";
    static char lines[most_lines * sizeof line];
    uint32_t followed[2] = {0, 0};
    lines[0] = 0;
    for (uint32_t count = 0; count < most_lines; count++) {
        memcpy(lines + count * (sizeof line - 1), line, sizeof line);
        start();
        scroll(wheel);
        uint32_t held = seen_at(finger_top);
        uint32_t grown = kit_node_of(&engine, held - 1);
        int64_t old = sdk_height(engine.frame.size[grown]);
        int64_t before[2] = {height_of(first_seen()), height_of(held)};
        uint32_t read = first_seen();
        kit_pointer(&engine, records_pointer_down, 100, finger_top);
        say(held - 1, lines);
        jui_engine_frame(&engine);
        int64_t way = (int64_t)sdk_height(engine.frame.size[kit_node_of(&engine, held - 1)]) - old;
        bool inside = way < long_side;
        followed[inside ? 1 : 0]++;
        CHECK_EQ_U64(test, (uint64_t)height_of(inside ? held : read), (uint64_t)before[inside ? 1 : 0]);
    }
    CHECK(test, followed[0] > 1 && followed[1] > 1);
}

static uint32_t layouts(bool down) {
    start();
    if (down) {
        kit_pointer(&engine, records_pointer_down, 100, finger_top);
        jui_engine_frame(&engine);
    }
    uint32_t before = engine.builds;
    say(0, longer);
    jui_engine_frame(&engine);
    return engine.builds - before;
}

static void a_hold_takes_one_layout_more_and_none_without_a_finger(ctest_t *test) {
    CHECK_EQ_U64(test, layouts(false), 1);
    CHECK_EQ_U64(test, layouts(true), 2);
}

static void what_a_finger_is_on_stays_at_the_top_too(ctest_t *test) {
    start();
    uint32_t held = seen_at(finger_top);
    int64_t before = height_of(held);
    kit_pointer(&engine, records_pointer_down, 100, finger_top);
    say(0, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(held), (uint64_t)before);
    CHECK(test, offset() > 0);
}

static void a_finger_at_the_top_leaves_the_top_where_it_is(ctest_t *test) {
    start();
    kit_pointer(&engine, records_pointer_down, 100, finger_top);
    say(text_total - 1, longer);
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_up, 100, finger_top);
    hold(short_side - narrower, long_side);
    CHECK_EQ_U64(test, offset(), 0);
}

static void what_a_finger_has_scrolled_to_stays(ctest_t *test) {
    start();
    scroll(wheel);
    kit_pointer(&engine, records_pointer_down, 100, finger_top);
    kit_pointer(&engine, records_pointer_move, 100, finger_top - 50);
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_move, 100, finger_top - wheel / 2);
    jui_engine_frame(&engine);
    uint32_t held = seen_at(finger_top - wheel / 2);
    int64_t before = height_of(held);
    CHECK(test, held < seen_at(finger_top));
    say(held, longer);
    say(held - 1, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(held), (uint64_t)before);
    say(held - 1, "Short");
    kit_pointer(&engine, records_pointer_move, 100, finger_top - wheel / 2 - 10);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(held), (uint64_t)(before - 10));
}

static void after_a_cancel_it_is_not_held(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t held = seen_at(finger_top);
    kit_pointer(&engine, records_pointer_down, 100, finger_top);
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_cancel, 100, finger_top);
    uint32_t read = first_seen();
    int64_t before = height_of(read);
    int64_t under = height_of(held);
    say(held - 1, longer);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)height_of(read), (uint64_t)before);
    CHECK(test, height_of(held) > under);
}

static bool restore(void) {
    static JuiSnapshotState state;
    uint32_t place = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    jui_replay_init(&replay, 1);
    bool applied = jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    applied = applied && jui_snapshot_find(log, &place, &state) == jui_snapshot_ok;
    while (applied && entry.kind != jui_replay_state && jui_replay_next(log, &place, &entry)) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    }
    return applied && entry.kind == jui_replay_state;
}

static void a_restored_page_turns_back_too(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t before = offset();
    hold(long_side, short_side);
    page(&twin);
    CHECK(test, restore());
    jui_engine_frame(&twin);
    hold_of(&twin, short_side, long_side);
    CHECK_EQ_U64(test, twin.frame.scrolls[0].offset, before);
}

static SdkSize editor_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(sdk_width(max), editor_height) : 0;
}

static void editor_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_field);
    sdk_focus(node, point, size);
    sdk_text_editor(node, 0, 0);
    sdk_a11y(node, sdk_role_textbox, sdk_slot_count);
    if (sdk_focused(node) != 0) {
        sdk_rect(sdk_point(sdk_left(point) + 4, sdk_top(point) + 4), sdk_size(2, 16), sdk_box_caret);
    }
}

static const SdkComponent editor_components[] = {{0, editor_measure, editor_paint, 0, 0}};
static const SdkPackage editor_package = {.abi_hash = sdk_abi_hash, .catalog_hash = turn_hash, .component_count = 1, .components = editor_components};

static uint64_t start_editor_glide(void) {
    start();
    kit_catalog(&engine, turn_catalog, "https://example.org/turn.json", turn_hash);
    kit_typed(&engine, field, turn_catalog, 0);
    kit_slot_bound(&engine, field, 0, "/note");
    kit_data_text(&engine, "/note", "Hello");
    (void)jui_engine_register(&engine, &editor_package);
    jui_engine_frame(&engine);
    scroll(wheel);
    kit_click(&engine, 20, jui_unsigned_part(height_of(field) + 10));
    jui_engine_frame(&engine);
    uint64_t time = 1000000;
    kit_touch_at(&engine, records_pointer_down, (KitPlace){100, 400, time});
    kit_touch_at(&engine, records_pointer_move, (KitPlace){100, 260, time + fling_step_us});
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){100, 120, time + fling_step_us * 2});
    jui_engine_frame(&engine);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){100, 120, time + fling_step_us * 3});
    jui_engine_frame(&engine);
    return time + fling_step_us * 3;
}

static void a_width_turn_stops_a_glide_when_revealing_the_caret(ctest_t *test) {
    uint64_t time = start_editor_glide();
    CHECK(test, engine.drag.gliding);
    while (height_of(field) + editor_height > 0 && engine.drag.gliding) {
        time += fling_step_us;
        kit_tick(&engine, time);
        jui_engine_frame(&engine);
    }
    CHECK(test, engine.drag.gliding);
    hold(long_side, short_side);
    CHECK(test, !engine.drag.gliding);
    uint32_t settled = offset();
    for (uint32_t i = 0; i < 10; i++) {
        time += fling_step_us;
        kit_tick(&engine, time);
        jui_engine_frame(&engine);
    }
    CHECK_EQ_U64(test, offset(), settled);
    CHECK(test, height_of(field) + 4 >= 0 && height_of(field) + 20 <= short_side);
}

static void a_restored_page_holds_what_the_finger_is_on(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t held = seen_at(finger_top);
    int64_t before = height_of(held);
    kit_pointer(&engine, records_pointer_down, 100, finger_top);
    jui_engine_frame(&engine);
    page(&twin);
    CHECK(test, restore());
    jui_engine_frame(&twin);
    kit_text(&engine, held - 1, "text", longer);
    kit_text(&twin, held - 1, "text", longer);
    jui_engine_frame(&engine);
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, (uint64_t)height_of(held), (uint64_t)before);
    CHECK_EQ_U64(test, twin.frame.scrolls[0].offset, offset());
    CHECK_EQ_U64(test, twin.frame.digest, engine.frame.digest);
}

CTEST_SUITE("turn",
            {"what_a_finger_has_scrolled_to_stays", what_a_finger_has_scrolled_to_stays},
            {"after_a_cancel_it_is_not_held", after_a_cancel_it_is_not_held},
            {"a_restored_page_holds_what_the_finger_is_on", a_restored_page_holds_what_the_finger_is_on},
            {"what_is_read_stays_when_a_text_above_gets_longer", what_is_read_stays_when_a_text_above_gets_longer},
            {"a_page_at_its_top_shows_what_gets_longer", a_page_at_its_top_shows_what_gets_longer},
            {"a_step_of_the_wheel_with_the_change_counts", a_step_of_the_wheel_with_the_change_counts},
            {"a_hold_takes_one_layout_more_and_none_without_a_finger", a_hold_takes_one_layout_more_and_none_without_a_finger},
            {"it_is_followed_no_further_than_the_window", it_is_followed_no_further_than_the_window},
            {"what_a_finger_is_on_stays", what_a_finger_is_on_stays},
            {"what_a_finger_is_on_stays_at_the_top_too", what_a_finger_is_on_stays_at_the_top_too},
            {"a_finger_at_the_top_leaves_the_top_where_it_is", a_finger_at_the_top_leaves_the_top_where_it_is},
            {"a_finger_goes_on_from_the_place_kept", a_finger_goes_on_from_the_place_kept},
            {"what_a_finger_scrolls_after_the_change_stays", what_a_finger_scrolls_after_the_change_stays},
            {"what_a_person_scrolls_after_the_change_stays", what_a_person_scrolls_after_the_change_stays},
            {"a_change_of_the_height_alone_keeps_nothing", a_change_of_the_height_alone_keeps_nothing},
            {"a_part_that_is_gone_is_not_waited_for", a_part_that_is_gone_is_not_waited_for},
            {"the_focused_field_in_sight_stays_in_sight", the_focused_field_in_sight_stays_in_sight},
            {"a_width_turn_stops_a_glide_when_revealing_the_caret", a_width_turn_stops_a_glide_when_revealing_the_caret},
            {"a_restored_page_turns_back_too", a_restored_page_turns_back_too},
            {"a_turned_page_keeps_its_first_part_in_sight", a_turned_page_keeps_its_first_part_in_sight},
            {"turned_there_and_back_the_page_stands_where_it_stood", turned_there_and_back_the_page_stands_where_it_stood},
            {"at_the_end_it_comes_back_to_the_end", at_the_end_it_comes_back_to_the_end},
            {"what_a_person_scrolls_after_the_turn_stays", what_a_person_scrolls_after_the_turn_stays},
            {"a_page_at_its_top_stays_there", a_page_at_its_top_stays_there})
