#include <stdio.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    item_total = 200,
    key_home = records_key_named_base + 9,
    key_end = records_key_named_base + 10,
    key_page_down = records_key_named_base + 12,
    start_time = 1000000,
    move_time = 8000,
    two_frames = 33000,
    long_wait = 1000000
};

static JuiEngine engine;
static char path[32];

static void items_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    for (uint32_t i = 0; i < item_total; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
    jui_engine_frame(&engine);
}

static const JuiScroll *only_scroll(void) {
    return engine.frame.scroll_count == 1 ? &engine.frame.scrolls[0] : 0;
}

static bool in_motion(void) {
    return engine.drag.gliding || engine.drag.springing;
}

static uint32_t offset_now(void) {
    jui_engine_frame(&engine);
    const JuiScroll *scroll = only_scroll();
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static void wheel_clamps_to_the_content(ctest_t *test) {
    items_screen();
    const JuiScroll *scroll = only_scroll();
    CHECK(test, scroll != 0);
    if (scroll == 0) {
        return;
    }
    uint32_t limit = jui_scroll_limit(scroll);
    CHECK(test, limit > 0);
    kit_scroll(&engine, 50, 50, 30);
    CHECK_EQ_U64(test, offset_now(), 30);
    kit_scroll(&engine, 50, 50, 100000);
    CHECK_EQ_U64(test, offset_now(), limit);
    kit_scroll(&engine, 50, 50, -100000);
    CHECK_EQ_U64(test, offset_now(), 0);
    kit_scroll(&engine, 500, 500, 30);
    CHECK_EQ_U64(test, offset_now(), 0);
}

static void sideways_wheel_moves_only_a_row_list(ctest_t *test) {
    items_screen();
    kit_scroll_sideways(&engine, 50, 50, 30);
    CHECK_EQ_U64(test, offset_now(), 0);
    kit_text(&engine, slot_root, "direction", "horizontal");
    jui_engine_frame(&engine);
    kit_scroll_sideways(&engine, 50, 50, 30);
    CHECK_EQ_U64(test, offset_now(), 30);
    kit_scroll_sideways(&engine, 50, 50, -10);
    CHECK_EQ_U64(test, offset_now(), 20);
}

static void part_of_a_row_shifts_the_content(ctest_t *test) {
    items_screen();
    kit_scroll(&engine, 50, 50, 37);
    jui_engine_frame(&engine);
    const JuiScroll *scroll = only_scroll();
    CHECK(test, scroll != 0);
    if (scroll == 0) {
        return;
    }
    uint32_t item = engine.frame.first[scroll->node];
    CHECK(test, scroll->remainder > 0 && scroll->remainder < sdk_height(engine.frame.size[item]));
    CHECK_EQ_U64(test, scroll->remainder + engine.frame.shift[scroll->node], 37);
    JuiShift shift = jui_frame_content_shift(&engine.frame, item);
    CHECK_EQ_U64(test, shift.down, scroll->remainder);
    CHECK_EQ_U64(test, shift.across, 0);
    CHECK_EQ_U64(test, jui_frame_outer_shift(&engine.frame, scroll->node).down, 0);
    SdkPoint inner = 0;
    CHECK(test, jui_frame_content_point(&engine.frame, item, sdk_point(50, 5), &inner));
    CHECK_EQ_U64(test, sdk_top(inner), 5 + scroll->remainder);
}

static void drag_follows_the_pointer_after_the_slop(ctest_t *test) {
    items_screen();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 150, start_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 146, start_time + move_time});
    CHECK_EQ_U64(test, offset_now(), 0);
    CHECK(test, !engine.drag.dragging);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 100, start_time + 2 * move_time});
    CHECK_EQ_U64(test, offset_now(), 50);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 60, start_time + 3 * move_time});
    CHECK_EQ_U64(test, offset_now(), 90);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 60, start_time + 4 * move_time});
    CHECK(test, in_motion());
    CHECK_EQ_U64(test, offset_now(), 90);
}

static void inertia_glides_and_stops(ctest_t *test) {
    items_screen();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 150, start_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 120, start_time + move_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 100, start_time + 2 * move_time});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 100, start_time + 2 * move_time});
    uint32_t released = offset_now();
    kit_tick(&engine, start_time + 3 * move_time);
    kit_tick(&engine, start_time + 5 * move_time);
    uint32_t glided = offset_now();
    CHECK(test, glided > released);
    for (uint32_t i = 0; i < 100 && in_motion(); i++) {
        kit_tick(&engine, start_time + (6 + 4 * i) * move_time);
    }
    CHECK(test, !in_motion());
    CHECK(test, offset_now() > glided);
}

static void a_leave_after_the_release_keeps_the_glide(ctest_t *test) {
    items_screen();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 150, start_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 120, start_time + move_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 100, start_time + 2 * move_time});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 100, start_time + 2 * move_time});
    CHECK(test, in_motion());
    kit_pointer_at(&engine, records_pointer_cancel, (KitPlace){0, 0, start_time + 3 * move_time});
    CHECK(test, in_motion());
    CHECK_EQ_U64(test, engine.focus.hover_row, jui_row_none);
}

static uint64_t clock_now;

static void flick(uint32_t from, uint32_t until) {
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, from, clock_now});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, (from + until) / 2, clock_now + move_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, until, clock_now + 2 * move_time});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, until, clock_now + 2 * move_time});
    clock_now += 2 * move_time;
}

static uint32_t run_for(uint32_t steps) {
    for (uint32_t i = 0; i < steps; i++) {
        clock_now += move_time;
        kit_tick(&engine, clock_now);
    }
    return offset_now();
}

static void ios_screen(uint32_t motion) {
    items_screen();
    clock_now = start_time;
    kit_preferences(&engine, motion, records_scroll_ios);
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static void ios_fling_slows_down_and_stops(ctest_t *test) {
    ios_screen(records_motion_full);
    flick(150, 110);
    uint32_t before = offset_now();
    uint32_t first = run_for(4) - before;
    uint32_t after = offset_now();
    uint32_t second = run_for(4) - after;
    CHECK(test, first > second && second > 0);
    run_for(400);
    CHECK(test, !in_motion());
}

static uint32_t glide_speed_after(uint32_t flicks) {
    ios_screen(records_motion_full);
    for (uint32_t i = 0; i + 1 < flicks; i++) {
        flick(150, 120);
        run_for(2);
    }
    flick(150, 120);
    return engine.drag.gliding ? engine.drag.speed : 0;
}

static uint32_t went_in_the_frame_of_the_lift(uint64_t began, uint64_t lifted) {
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 150, start_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 120, start_time + move_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 100, start_time + 2 * move_time});
    kit_tick(&engine, began);
    uint32_t held = offset_now();
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 100, lifted});
    return offset_now() - held;
}

static void a_glide_begins_in_the_frame_of_the_lift(ctest_t *test) {
    uint64_t lifted = start_time + 2 * move_time;
    uint64_t began = start_time + 4 * move_time;
    items_screen();
    CHECK(test, went_in_the_frame_of_the_lift(began, lifted) > 0);
    ios_screen(records_motion_full);
    CHECK(test, went_in_the_frame_of_the_lift(began, lifted) > 0);
    ios_screen(records_motion_full);
    CHECK_EQ_U64(test, went_in_the_frame_of_the_lift(began, began), 0);
}

static void a_lift_that_waited_begins_with_a_small_step(ctest_t *test) {
    uint64_t lifted = start_time + 2 * move_time;
    items_screen();
    uint32_t soon = went_in_the_frame_of_the_lift(lifted + two_frames, lifted);
    items_screen();
    CHECK_EQ_U64(test, went_in_the_frame_of_the_lift(lifted + long_wait, lifted), soon);
    ios_screen(records_motion_full);
    soon = went_in_the_frame_of_the_lift(lifted + two_frames, lifted);
    ios_screen(records_motion_full);
    CHECK_EQ_U64(test, went_in_the_frame_of_the_lift(lifted + long_wait, lifted), soon);
}

static void a_fling_glides_like_ios(ctest_t *test) {
    ios_screen(records_motion_full);
    flick(150, 118);
    CHECK_EQ_U64(test, engine.drag.speed, 2000000);
    uint32_t released = offset_now();
    uint32_t ticks = 0;
    while (in_motion() && ticks < 1000) {
        run_for(1);
        ticks++;
    }
    uint32_t glided = offset_now() - released;
    CHECK(test, glided > 950 && glided < 1010);
    CHECK(test, ticks * 8 > 2250 && ticks * 8 < 2800);
}

static void two_flicks_go_further(ctest_t *test) {
    ios_screen(records_motion_full);
    flick(140, 100);
    uint32_t once = run_for(31);
    ios_screen(records_motion_full);
    flick(140, 100);
    run_for(4);
    flick(140, 100);
    uint32_t twice = run_for(25);
    CHECK(test, twice > once + once / 2);
}

static void repeated_flicks_speed_up(ctest_t *test) {
    uint32_t once = glide_speed_after(1);
    uint32_t twice = glide_speed_after(2);
    uint32_t thrice = glide_speed_after(3);
    CHECK_EQ_U64(test, once, 1875000);
    CHECK(test, twice > once && thrice > twice);
    CHECK(test, thrice <= 24000u * 1000u);
}

static uint32_t release_speed_of_a_sharp_flick(uint32_t profile) {
    items_screen();
    kit_preferences(&engine, records_motion_full, profile);
    jui_engine_frame(&engine);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 190, start_time});
    for (uint32_t i = 1; i <= 7; i++) {
        kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 190 - 3 * i * i, start_time + i * move_time});
    }
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 43, start_time + 7 * move_time});
    return engine.drag.velocity;
}

static void a_sharp_flick_glides_slower_in_the_ios_feel(ctest_t *test) {
    CHECK_EQ_U64(test, release_speed_of_a_sharp_flick(records_scroll_android), 5250);
    CHECK_EQ_U64(test, release_speed_of_a_sharp_flick(records_scroll_ios), 3712);
}

static void pull_past_the_top_is_bounded_and_springs_back(ctest_t *test) {
    ios_screen(records_motion_full);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 20, clock_now});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 190, clock_now + move_time});
    jui_engine_frame(&engine);
    int32_t pulled = engine.drag.over;
    CHECK(test, pulled < 0 && pulled >= -60);
    CHECK_EQ_U64(test, (uint64_t)only_scroll()->over, (uint64_t)pulled);
    CHECK(test, jui_frame_content_shift(&engine.frame, engine.frame.first[only_scroll()->node]).down == pulled);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 190, clock_now + 7 * move_time});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 190, clock_now + 7 * move_time});
    clock_now += 7 * move_time;
    CHECK(test, in_motion());
    run_for(4);
    CHECK(test, engine.drag.over > pulled && engine.drag.over <= 0);
    run_for(200);
    CHECK(test, !in_motion());
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, offset_now(), 0);
}

static void a_finger_that_catches_the_bounce_holds_it(ctest_t *test) {
    ios_screen(records_motion_full);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 20, clock_now});
    kit_touch_at(&engine, records_pointer_move, (KitPlace){50, 190, clock_now + move_time});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 190, clock_now + 7 * move_time});
    clock_now += 7 * move_time;
    run_for(4);
    int32_t caught = engine.drag.over;
    CHECK(test, caught < 0);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 100, clock_now});
    run_for(3);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, (uint64_t)caught);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){50, 98, clock_now});
    CHECK(test, engine.drag.over > caught && engine.drag.over < 0);
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 98, clock_now});
    run_for(200);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK(test, !in_motion());
}

static uint32_t moved_after_catch(uint32_t scroll) {
    items_screen();
    clock_now = start_time;
    kit_preferences(&engine, records_motion_full, scroll);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 150, clock_now});
    kit_touch_at(&engine, records_pointer_move, (KitPlace){50, 100, clock_now + move_time});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 100, clock_now + move_time});
    clock_now += move_time;
    run_for(4);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 100, clock_now});
    uint32_t caught = run_for(2);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){50, 97, clock_now});
    return offset_now() - caught;
}

static void a_caught_list_follows_the_first_move(ctest_t *test) {
    CHECK_EQ_U64(test, moved_after_catch(records_scroll_ios), 3);
    CHECK_EQ_U64(test, moved_after_catch(records_scroll_android), 3);
}

static void the_digest_sees_the_rubber_band(ctest_t *test) {
    ios_screen(records_motion_full);
    uint64_t rest = jui_frame_digest(&engine.frame);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 20, clock_now});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 190, clock_now + move_time});
    jui_engine_frame(&engine);
    CHECK(test, only_scroll()->over < 0);
    uint64_t pulled = jui_frame_digest(&engine.frame);
    CHECK(test, pulled != rest);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 190, clock_now + move_time});
    clock_now += move_time;
    run_for(250);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, jui_frame_digest(&engine.frame), rest);
}

static void a_fling_into_the_end_bounces(ctest_t *test) {
    ios_screen(records_motion_full);
    uint32_t limit = jui_scroll_limit(only_scroll());
    kit_key(&engine, key_end, 0);
    kit_scroll(&engine, 50, 50, -200);
    CHECK_EQ_U64(test, offset_now(), limit - 200);
    flick(150, 110);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    int32_t most = 0;
    for (uint32_t i = 0; i < 100; i++) {
        run_for(1);
        most = engine.drag.over > most ? engine.drag.over : most;
    }
    CHECK(test, most > 0 && most <= 60);
    CHECK(test, !in_motion());
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, offset_now(), limit);
}

static void reduced_motion_never_overscrolls(ctest_t *test) {
    ios_screen(records_motion_reduced);
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 20, clock_now});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 190, clock_now + move_time});
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 190, clock_now + move_time});
    CHECK(test, !in_motion());
    flick(150, 100);
    uint32_t released = offset_now();
    CHECK(test, !in_motion());
    CHECK_EQ_U64(test, run_for(10), released);
}

static void android_has_no_rubber_band(ctest_t *test) {
    items_screen();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 20, start_time});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 190, start_time + move_time});
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, offset_now(), 0);
}

static void desktop_screen(void) {
    items_screen();
    clock_now = start_time;
    kit_preferences(&engine, records_motion_full, records_scroll_desktop);
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static void desktop_drag_follows_but_never_flings(ctest_t *test) {
    desktop_screen();
    flick(150, 100);
    uint32_t released = offset_now();
    CHECK_EQ_U64(test, released, 50);
    CHECK(test, !in_motion());
    CHECK_EQ_U64(test, run_for(10), released);
}

static void desktop_has_no_rubber_band(ctest_t *test) {
    desktop_screen();
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){50, 20, clock_now});
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){50, 190, clock_now + move_time});
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, offset_now(), 0);
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){50, 190, clock_now + move_time});
    CHECK(test, !in_motion());
}

static void desktop_wheel_moves_at_once(ctest_t *test) {
    desktop_screen();
    kit_scroll(&engine, 50, 50, 120);
    CHECK_EQ_U64(test, offset_now(), 120);
    CHECK(test, !in_motion());
    kit_scroll(&engine, 50, 50, -500);
    CHECK_EQ_U64(test, offset_now(), 0);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
}

static void keys_page_and_jump(ctest_t *test) {
    items_screen();
    uint32_t limit = jui_scroll_limit(only_scroll());
    kit_key(&engine, key_page_down, 0);
    CHECK_EQ_U64(test, offset_now(), 160);
    kit_key(&engine, key_end, 0);
    CHECK_EQ_U64(test, offset_now(), limit);
    kit_key(&engine, key_home, 0);
    CHECK_EQ_U64(test, offset_now(), 0);
}

static void numbers_are_bounded_when_they_get_narrower(ctest_t *test) {
    CHECK_EQ_I64(test, jui_signed_part(0), 0);
    CHECK_EQ_I64(test, jui_signed_part(-1), -1);
    CHECK_EQ_I64(test, jui_signed_part(INT32_MAX), INT32_MAX);
    CHECK_EQ_I64(test, jui_signed_part((int64_t)INT32_MAX + 1), INT32_MAX);
    CHECK_EQ_I64(test, jui_signed_part(INT32_MIN), -INT32_MAX);
    CHECK_EQ_I64(test, jui_signed_part(INT64_MAX), INT32_MAX);
    CHECK_EQ_I64(test, jui_signed_part(INT64_MIN), -INT32_MAX);
    CHECK_EQ_U64(test, jui_unsigned_part(0), 0);
    CHECK_EQ_U64(test, jui_unsigned_part(-1), 0);
    CHECK_EQ_U64(test, jui_unsigned_part(INT64_MIN), 0);
    CHECK_EQ_U64(test, jui_unsigned_part((int64_t)INT32_MAX + 1), (uint64_t)INT32_MAX + 1);
    CHECK_EQ_U64(test, jui_unsigned_part(UINT32_MAX), UINT32_MAX);
    CHECK_EQ_U64(test, jui_unsigned_part((int64_t)UINT32_MAX + 1), UINT32_MAX);
    CHECK_EQ_U64(test, jui_unsigned_of(UINT32_MAX - 1), UINT32_MAX - 1);
    CHECK_EQ_U64(test, jui_unsigned_of((uint64_t)UINT32_MAX + 1), UINT32_MAX);
    CHECK_EQ_U64(test, jui_unsigned_of(UINT64_MAX), UINT32_MAX);
}

static void the_low_half_is_the_rest_by_two_to_the_32(ctest_t *test) {
    CHECK_EQ_U64(test, jui_low_half(0), 0);
    CHECK_EQ_U64(test, jui_low_half(UINT32_MAX), UINT32_MAX);
    CHECK_EQ_U64(test, jui_low_half((uint64_t)UINT32_MAX + 1), 0);
    CHECK_EQ_U64(test, jui_low_half(0x123456789abcdef0u), 0x9abcdef0u);
}

CTEST_SUITE("scroll",
           { "wheel_clamps_to_the_content", wheel_clamps_to_the_content },
           { "sideways_wheel_moves_only_a_row_list", sideways_wheel_moves_only_a_row_list },
           { "part_of_a_row_shifts_the_content", part_of_a_row_shifts_the_content },
           { "drag_follows_the_pointer_after_the_slop", drag_follows_the_pointer_after_the_slop },
           { "inertia_glides_and_stops", inertia_glides_and_stops },
           { "a_glide_begins_in_the_frame_of_the_lift", a_glide_begins_in_the_frame_of_the_lift },
           { "a_lift_that_waited_begins_with_a_small_step", a_lift_that_waited_begins_with_a_small_step },
           { "a_leave_after_the_release_keeps_the_glide", a_leave_after_the_release_keeps_the_glide },
           { "keys_page_and_jump", keys_page_and_jump },
           { "ios_fling_slows_down_and_stops", ios_fling_slows_down_and_stops },
           { "repeated_flicks_speed_up", repeated_flicks_speed_up },
           { "two_flicks_go_further", two_flicks_go_further },
           { "a_sharp_flick_glides_slower_in_the_ios_feel", a_sharp_flick_glides_slower_in_the_ios_feel },
           { "a_fling_glides_like_ios", a_fling_glides_like_ios },
           { "a_finger_that_catches_the_bounce_holds_it", a_finger_that_catches_the_bounce_holds_it },
           { "a_caught_list_follows_the_first_move", a_caught_list_follows_the_first_move },
           { "pull_past_the_top_is_bounded_and_springs_back", pull_past_the_top_is_bounded_and_springs_back },
           { "a_fling_into_the_end_bounces", a_fling_into_the_end_bounces },
           { "the_digest_sees_the_rubber_band", the_digest_sees_the_rubber_band },
           { "reduced_motion_never_overscrolls", reduced_motion_never_overscrolls },
           { "android_has_no_rubber_band", android_has_no_rubber_band },
           { "desktop_drag_follows_but_never_flings", desktop_drag_follows_but_never_flings },
           { "desktop_has_no_rubber_band", desktop_has_no_rubber_band },
           { "desktop_wheel_moves_at_once", desktop_wheel_moves_at_once },
           { "numbers_are_bounded_when_they_get_narrower", numbers_are_bounded_when_they_get_narrower },
           { "the_low_half_is_the_rest_by_two_to_the_32", the_low_half_is_the_rest_by_two_to_the_32 })
