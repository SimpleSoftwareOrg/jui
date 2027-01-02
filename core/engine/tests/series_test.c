#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_list,
    slot_other,
    item_total = 300,
    start_time = 1000000,
    move_time = 8000,
    tall = 480,
    stroke_moves = 16,
    ios_slop = 10
};

static JuiEngine engine;
static uint64_t clock_now;
static uint32_t finger_left = 50;

static const JuiScroll *only_scroll(void) {
    return engine.frame.scroll_count == 1 ? &engine.frame.scrolls[0] : 0;
}

static uint32_t offset_now(void) {
    jui_engine_frame(&engine);
    const JuiScroll *scroll = only_scroll();
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static bool in_motion(void) {
    return engine.drag.gliding || engine.drag.springing;
}

static uint32_t run_for(uint32_t steps) {
    for (uint32_t i = 0; i < steps; i++) {
        clock_now += move_time;
        kit_tick(&engine, clock_now);
    }
    return offset_now();
}

static void list_of_items(uint32_t slot, const char *name) {
    kit_component(&engine, slot, name, "List");
    kit_template(&engine, slot, slot_item, "/items");
}

static void open_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, tall);
    finger_left = 50;
}

static void show_items(uint32_t profile) {
    kit_component(&engine, slot_item, "item", "Text");
    kit_text(&engine, slot_item, "text", "Item");
    kit_data_length(&engine, "/items", item_total);
    clock_now = start_time;
    kit_preferences(&engine, records_motion_full, profile);
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static void tall_screen(uint32_t profile) {
    open_screen();
    list_of_items(slot_root, "root");
    show_items(profile);
}

static void two_lists(void) {
    static const uint32_t lists[] = {slot_list, slot_other};
    open_screen();
    kit_component(&engine, slot_root, "root", "Row");
    kit_children(&engine, slot_root, lists, 2);
    list_of_items(slot_list, "list");
    list_of_items(slot_other, "other");
    kit_number(&engine, slot_list, "weight", 1);
    kit_number(&engine, slot_other, "weight", 1);
    show_items(records_scroll_ios);
}

static uint32_t stroke_held(uint32_t from, int32_t way, uint64_t held) {
    kit_touch_at(&engine, records_pointer_down, (KitPlace){finger_left, from, clock_now});
    clock_now += held;
    for (int32_t i = 1; i <= stroke_moves; i++) {
        clock_now += move_time;
        kit_touch_at(&engine, records_pointer_move, (KitPlace){finger_left, (uint32_t)((int32_t)from + way * i / stroke_moves), clock_now});
    }
    kit_touch_at(&engine, records_pointer_up, (KitPlace){finger_left, (uint32_t)((int32_t)from + way), clock_now});
    return engine.drag.gliding ? (engine.drag.gain + 5) / 10 : 0;
}

static uint32_t stroke_turned(uint32_t from, int32_t out, int32_t back, int32_t onward) {
    int32_t place = (int32_t)from;
    const int32_t ways[3] = {out, back, onward};
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, from, clock_now});
    for (uint32_t i = 0; i < 24; i++) {
        place += ways[i / 8] / 8;
        clock_now += move_time;
        kit_touch_at(&engine, records_pointer_move, (KitPlace){50, (uint32_t)place, clock_now});
    }
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, (uint32_t)place, clock_now});
    return engine.drag.gliding ? (engine.drag.gain + 5) / 10 : 0;
}

static uint32_t stroke(uint32_t from, int32_t way) {
    return stroke_held(from, way, 0);
}

static uint32_t stroke_after(uint64_t held) {
    return stroke_held(460, -(216 + ios_slop), held);
}

static uint32_t stroke_up(uint32_t way) {
    return stroke(460, -(int32_t)(way + ios_slop));
}

static void check_gains(ctest_t *test, uint32_t way, const uint32_t *gains, uint32_t count) {
    tall_screen(records_scroll_ios);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t gain = stroke_up(way);
        CHECK(test, gain + 1 >= gains[i] && gain <= gains[i] + 1);
        run_for(2);
    }
}

static void quick_flicks_speed_up_from_the_fourth_on(ctest_t *test) {
    static const uint32_t longest[12] = {100, 100, 100, 190, 325, 505, 730, 1000, 1315, 1600, 1600, 1600};
    static const uint32_t usual[12] = {100, 100, 100, 179, 298, 456, 654, 892, 1169, 1485, 1600, 1600};
    static const uint32_t robot[8] = {100, 100, 100, 152, 230, 334, 464, 620};
    check_gains(test, 216, longest, 12);
    check_gains(test, 300, longest, 10);
    check_gains(test, 125, robot, 8);
    check_gains(test, 190, usual, 12);
}

static void five_flicks(void) {
    tall_screen(records_scroll_ios);
    for (uint32_t i = 0; i < 5; i++) {
        (void)stroke_up(216);
        run_for(2);
    }
}

static void a_series_ends_with_its_glide(ctest_t *test) {
    five_flicks();
    CHECK_EQ_U64(test, stroke_up(216), 505);
    five_flicks();
    CHECK_EQ_U64(test, stroke(100, 216 + ios_slop), 100);
    five_flicks();
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 200, clock_now});
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 200, clock_now + move_time});
    run_for(2);
    CHECK_EQ_U64(test, stroke_up(216), 100);
    five_flicks();
    run_for(600);
    CHECK(test, !in_motion());
    CHECK_EQ_U64(test, stroke(100, 216 + ios_slop), 100);
}

static void a_series_lasts_a_second_and_no_slow_or_late_drag(ctest_t *test) {
    five_flicks();
    run_for(122);
    CHECK_EQ_U64(test, stroke_up(216), 505);
    five_flicks();
    run_for(126);
    CHECK(test, in_motion());
    CHECK_EQ_U64(test, stroke_up(216), 100);
    five_flicks();
    CHECK_EQ_U64(test, stroke_up(54), 100);
    CHECK_EQ_U64(test, stroke_up(216), 100);
    five_flicks();
    CHECK(test, stroke_up(70) > 325);
    five_flicks();
    CHECK_EQ_U64(test, stroke_after(100000), 505);
    five_flicks();
    CHECK_EQ_U64(test, stroke_after(300000), 100);
}

static void a_flick_that_turns_ends_its_series(ctest_t *test) {
    five_flicks();
    CHECK_EQ_U64(test, stroke_turned(400, -120, 64, -200), 100);
    five_flicks();
    CHECK_EQ_U64(test, stroke_turned(300, 64, -120, -160), 100);
    five_flicks();
    CHECK(test, stroke_turned(400, -120, 8, -200) > 325);
}

static void a_flick_that_leaves_backwards_ends_its_series(ctest_t *test) {
    five_flicks();
    kit_touch_at(&engine, records_pointer_down, (KitPlace){50, 460, clock_now});
    for (uint32_t i = 1; i <= stroke_moves + 3; i++) {
        uint32_t back = i > stroke_moves ? (i - stroke_moves) * 3 : 0;
        uint32_t upward = i > stroke_moves ? stroke_moves : i;
        clock_now += i > stroke_moves ? move_time / 4 : move_time;
        kit_touch_at(&engine, records_pointer_move, (KitPlace){50, 460 - upward * 14 + back, clock_now});
    }
    kit_touch_at(&engine, records_pointer_up, (KitPlace){50, 460 - stroke_moves * 14 + 9, clock_now});
    CHECK(test, engine.drag.gliding && !engine.drag.forward && engine.drag.velocity > 550);
    CHECK_EQ_U64(test, engine.drag.gain, 1000);
}

static void a_series_stays_with_its_list(ctest_t *test) {
    two_lists();
    CHECK_EQ_U64(test, engine.frame.scroll_count, 2);
    for (uint32_t i = 0; i < 5; i++) {
        (void)stroke_up(216);
        run_for(2);
    }
    CHECK(test, engine.frame.scrolls[0].offset > 0 && engine.frame.scrolls[1].offset == 0);
    finger_left = 300;
    CHECK_EQ_U64(test, stroke_up(216), 100);
    run_for(2);
    CHECK(test, engine.frame.scrolls[1].offset > 0);
}

static bool view_is_filled(void) {
    const JuiFrame *frame = &engine.frame;
    const JuiScroll *scroll = only_scroll();
    uint32_t first = frame->first[scroll->node];
    uint32_t last = first + frame->count[scroll->node] - 1;
    uint32_t start = sdk_top(scroll->rect.point) + scroll->remainder;
    return sdk_top(frame->point[first]) <= start && sdk_top(frame->point[last]) + sdk_height(frame->size[last]) >= start + tall;
}

static uint32_t flicks_to_the_top_speed(uint32_t count) {
    tall_screen(records_scroll_ios);
    kit_data_length(&engine, "/items", count);
    jui_engine_frame(&engine);
    for (uint32_t i = 0; i < 12 && engine.drag.gain != 16000; i++) {
        (void)stroke_up(300);
        run_for(2);
    }
    return engine.drag.speed;
}

static void the_view_stays_filled_at_the_top_speed(ctest_t *test) {
    CHECK(test, flicks_to_the_top_speed(200000) > 35000000);
    uint32_t farthest = 0;
    for (uint32_t i = 0; i < 400 && in_motion(); i++) {
        uint32_t before = offset_now();
        run_for(1);
        CHECK(test, view_is_filled());
        farthest = offset_now() - before > farthest ? offset_now() - before : farthest;
    }
    CHECK(test, farthest > tall / 2);
}

static void run_into_the_end(void) {
    for (uint32_t i = 0; i < 400 && !engine.drag.springing; i++) {
        run_for(1);
    }
}

static void check_way_back(ctest_t *test) {
    int32_t before = 0;
    uint32_t turns = 0;
    for (uint32_t i = 0; i < 200 && in_motion(); i++) {
        run_for(1);
        int32_t over = engine.drag.over;
        CHECK(test, over >= 0 && over <= tall);
        turns += turns == 0 ? over < before : over > before;
        before = over;
    }
    CHECK_EQ_U64(test, turns, 1);
}

static void a_fast_series_ends_in_one_bounce(ctest_t *test) {
    CHECK(test, flicks_to_the_top_speed(600) > 35000000);
    run_into_the_end();
    CHECK(test, engine.drag.springing);
    check_way_back(test);
    CHECK(test, !in_motion() && engine.drag.over == 0);
    CHECK_EQ_U64(test, offset_now(), jui_scroll_limit(only_scroll()));
}

static void android_flicks_stay_as_they_are(ctest_t *test) {
    tall_screen(records_scroll_android);
    (void)stroke_up(216);
    uint32_t once = engine.drag.fling_distance;
    for (uint32_t i = 0; i < 6; i++) {
        run_for(2);
        (void)stroke_up(216);
        CHECK_EQ_U64(test, engine.drag.fling_distance, once);
    }
}

CTEST_SUITE("series",
           { "quick_flicks_speed_up_from_the_fourth_on", quick_flicks_speed_up_from_the_fourth_on },
           { "a_series_ends_with_its_glide", a_series_ends_with_its_glide },
           { "a_flick_that_turns_ends_its_series", a_flick_that_turns_ends_its_series },
           { "a_flick_that_leaves_backwards_ends_its_series", a_flick_that_leaves_backwards_ends_its_series },
           { "a_series_stays_with_its_list", a_series_stays_with_its_list },
            { "a_series_lasts_a_second_and_no_slow_or_late_drag", a_series_lasts_a_second_and_no_slow_or_late_drag },
           { "the_view_stays_filled_at_the_top_speed", the_view_stays_filled_at_the_top_speed },
           { "a_fast_series_ends_in_one_bounce", a_fast_series_ends_in_one_bounce },
           { "android_flicks_stay_as_they_are", android_flicks_stay_as_they_are })
