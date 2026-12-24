#include <stdio.h>

#include "core/engine/engine.h"
#include "core/frame/scroll.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { text_total = 20, slot_root = text_total, field = 7, name_bytes = 8 };
enum { short_side = 200, long_side = 500, wheel = 300, far_away = 100000 };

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

static uint32_t first_seen(void) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t node = 1; node < frame->nodes; node++) {
        if (frame->count[node] == 0 && sdk_top(frame->point[node]) >= sdk_top(frame->scrolls[0].rect.point)) {
            return jui_component_slot_id(&engine.tables, frame->row[node]);
        }
    }
    return slot_root;
}

static void a_turned_page_keeps_its_first_part_in_sight(ctest_t *test) {
    start();
    scroll(wheel);
    uint32_t before = first_seen();
    hold(long_side, short_side);
    CHECK_EQ_U64(test, first_seen(), before);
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
    CHECK_EQ_U64(test, jui_frame_anchor(&engine, engine.frame.scrolls[0].node).key, 0);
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

static int64_t height_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    return (int64_t)sdk_top(engine.frame.point[node]) - jui_frame_content_shift(&engine.frame, node).down;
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

CTEST_SUITE("turn",
            {"a_change_of_the_height_alone_keeps_nothing", a_change_of_the_height_alone_keeps_nothing},
            {"a_part_that_is_gone_is_not_waited_for", a_part_that_is_gone_is_not_waited_for},
            {"the_focused_field_in_sight_stays_in_sight", the_focused_field_in_sight_stays_in_sight},
            {"a_restored_page_turns_back_too", a_restored_page_turns_back_too},
            {"a_turned_page_keeps_its_first_part_in_sight", a_turned_page_keeps_its_first_part_in_sight},
            {"turned_there_and_back_the_page_stands_where_it_stood", turned_there_and_back_the_page_stands_where_it_stood},
            {"at_the_end_it_comes_back_to_the_end", at_the_end_it_comes_back_to_the_end},
            {"what_a_person_scrolls_after_the_turn_stays", what_a_person_scrolls_after_the_turn_stays},
            {"a_page_at_its_top_stays_there", a_page_at_its_top_stays_there})
