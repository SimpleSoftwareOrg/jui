#include <stdio.h>

#include "core/engine/engine.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { slot_root, slot_named, item_total = 60, older = 10 };
enum { screen_width = 300, screen_height = 200, wheel = 70, name_bytes = 16, across = 20, step_time = 16000 };

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

typedef struct {
    uint32_t slot;
    SdkPoint point;
} Seen;

static Seen first_seen(JuiEngine *target) {
    uint32_t child = kit_first_item(target, 0);
    return (Seen){jui_component_slot_id(&target->tables, target->frame.row[child]), target->frame.point[child]};
}

static Seen name_children(JuiEngine *target, uint32_t from) {
    uint32_t children[item_total];
    for (uint32_t i = from; i < item_total; i++) {
        children[i - from] = slot_named + i;
    }
    kit_children(target, slot_root, children, item_total - from);
    jui_engine_frame(target);
    return first_seen(target);
}

static void put_child(JuiEngine *target, uint32_t child) {
    char name[name_bytes];
    snprintf(name, sizeof name, "child%u", child);
    kit_component(target, slot_named + child, name, child % 3 == 0 ? "Slider" : "Text");
    kit_text(target, slot_named + child, "text", name);
}

static void page_of_children(JuiEngine *target, bool backward) {
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, screen_width, screen_height);
    kit_component(target, slot_root, "root", "List");
    for (uint32_t i = 0; i < item_total; i++) {
        put_child(target, backward ? item_total - 1 - i : i);
    }
}

static Seen turned(void) {
    (void)kit_scroll(&engine, 1, 1, wheel);
    jui_engine_frame(&engine);
    return first_seen(&engine);
}

static void children_put_in_front_leave_what_is_read(ctest_t *test) {
    page_of_children(&engine, false);
    (void)name_children(&engine, older);
    for (uint32_t i = 1; i <= older; i++) {
        Seen before = turned();
        Seen more = name_children(&engine, 0);
        CHECK_EQ_U64(test, more.slot, before.slot);
        CHECK_EQ_U64(test, more.point, before.point);
        CHECK_EQ_U64(test, name_children(&engine, older).point, before.point);
    }
}

static void at_the_very_top_the_new_children_show(ctest_t *test) {
    page_of_children(&engine, false);
    Seen before = name_children(&engine, older);
    Seen more = name_children(&engine, 0);
    CHECK_EQ_U64(test, more.slot + older, before.slot);
    CHECK_EQ_U64(test, more.point, before.point);
}

static bool restore(void) {
    static JuiSnapshotState state;
    uint32_t offset = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    jui_replay_init(&replay, 1);
    bool applied = jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    applied = applied && jui_snapshot_find(log, &offset, &state) == jui_snapshot_ok;
    while (applied && entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry)) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    }
    return applied && entry.kind == jui_replay_state;
}

static void a_restored_page_finds_its_child_in_another_row(ctest_t *test) {
    page_of_children(&engine, false);
    (void)name_children(&engine, older);
    Seen before = turned();
    page_of_children(&twin, true);
    CHECK(test, restore());
    CHECK(test, jui_component_row(&twin.tables, before.slot) != jui_component_row(&engine.tables, before.slot));
    Seen more = name_children(&twin, 0);
    CHECK_EQ_U64(test, more.slot, before.slot);
    CHECK_EQ_U64(test, more.point, before.point);
}

static uint64_t now;

static void finger(uint32_t phase, uint32_t down) {
    now += step_time;
    (void)kit_touch_at(&engine, phase, (KitPlace){.left = across, .top = down, .time = now});
}

static void touch(uint32_t phase, uint32_t down) {
    finger(phase, down);
    jui_engine_frame(&engine);
}

static int64_t height_of(uint32_t child) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (jui_component_slot_id(&engine.tables, frame->row[node]) == slot_named + child + 1) {
            return (int64_t)sdk_top(frame->point[node]) - jui_frame_content_shift(frame, node).down;
        }
    }
    return screen_height;
}

static void at_the_top_under(uint32_t profile) {
    page_of_children(&engine, false);
    kit_preferences(&engine, records_motion_full, profile);
    (void)name_children(&engine, older);
}

static void under_a_finger_at_the_top_all_stays(ctest_t *test) {
    at_the_top_under(records_scroll_android);
    int64_t before = height_of(older);
    finger(records_pointer_down, 100);
    (void)name_children(&engine, 0);
    CHECK_EQ_I64(test, height_of(older), before);
    touch(records_pointer_up, 100);
    CHECK_EQ_I64(test, height_of(older), before);
    (void)name_children(&engine, older);
    CHECK_EQ_I64(test, height_of(older), before);
    CHECK_EQ_U64(test, name_children(&engine, 0).slot, slot_named);
}

static void a_finger_that_pulls_goes_on_from_where_it_is(ctest_t *test) {
    const uint32_t profiles[] = {records_scroll_android, records_scroll_ios};
    for (uint32_t i = 0; i < 2; i++) {
        at_the_top_under(profiles[i]);
        touch(records_pointer_down, 100);
        touch(records_pointer_move, 60);
        touch(records_pointer_move, 130);
        int64_t pulled = height_of(older);
        (void)name_children(&engine, 0);
        CHECK_EQ_I64(test, height_of(older), pulled);
        touch(records_pointer_move, 120);
        CHECK_EQ_I64(test, height_of(older), pulled - 10);
        touch(records_pointer_move, 150);
        CHECK_EQ_I64(test, height_of(older), pulled + 20);
    }
}

static void a_list_that_springs_back_is_still_held(ctest_t *test) {
    at_the_top_under(records_scroll_ios);
    int64_t rest = height_of(older);
    touch(records_pointer_down, 60);
    touch(records_pointer_move, 160);
    touch(records_pointer_up, 160);
    int64_t pulled = height_of(older);
    CHECK(test, pulled > rest);
    (void)name_children(&engine, 0);
    CHECK_EQ_I64(test, height_of(older), pulled);
    for (uint32_t i = 0; i < 100; i++) {
        now += step_time;
        (void)kit_tick(&engine, now);
        jui_engine_frame(&engine);
    }
    CHECK_EQ_I64(test, height_of(older), rest);
}

static void the_row_with_the_keyboard_stays_in_view(ctest_t *test) {
    at_the_top_under(records_scroll_desktop);
    (void)kit_key(&engine, records_key_named_base + records_named_tab, 0);
    jui_engine_frame(&engine);
    uint32_t named = jui_component_slot_id(&engine.tables, engine.focus.row) - slot_named - 1;
    int64_t before = height_of(named);
    (void)name_children(&engine, 0);
    CHECK(test, engine.focus.keyboard == jui_focus_shown && named >= older);
    CHECK_EQ_I64(test, height_of(named), before);
}

static void flick_with(uint32_t from) {
    at_the_top_under(records_scroll_android);
    touch(records_pointer_down, 60);
    touch(records_pointer_move, 150);
    touch(records_pointer_move, 135);
    (void)name_children(&engine, from);
    touch(records_pointer_move, 110);
    touch(records_pointer_move, 85);
    finger(records_pointer_up, 85);
}

static void a_flick_right_after_new_rows_keeps_its_way_and_speed(ctest_t *test) {
    flick_with(older);
    uint32_t speed = engine.drag.velocity;
    CHECK(test, speed > 0 && engine.drag.forward && jui_engine_gliding(&engine));
    flick_with(0);
    CHECK_EQ_U64(test, engine.drag.velocity, speed);
    CHECK(test, engine.drag.forward && jui_engine_gliding(&engine));
    int64_t lifted = height_of(older + 5);
    now += step_time;
    (void)kit_tick(&engine, now);
    jui_engine_frame(&engine);
    CHECK(test, height_of(older + 5) < lifted);
}

CTEST_SUITE("named_children",
            {"children_put_in_front_leave_what_is_read", children_put_in_front_leave_what_is_read},
            {"at_the_very_top_the_new_children_show", at_the_very_top_the_new_children_show},
            {"a_restored_page_finds_its_child_in_another_row", a_restored_page_finds_its_child_in_another_row},
            {"under_a_finger_at_the_top_all_stays", under_a_finger_at_the_top_all_stays},
            {"a_finger_that_pulls_goes_on_from_where_it_is", a_finger_that_pulls_goes_on_from_where_it_is},
            {"a_list_that_springs_back_is_still_held", a_list_that_springs_back_is_still_held},
            {"a_flick_right_after_new_rows_keeps_its_way_and_speed", a_flick_right_after_new_rows_keeps_its_way_and_speed},
            {"the_row_with_the_keyboard_stays_in_view", the_row_with_the_keyboard_stays_in_view})
