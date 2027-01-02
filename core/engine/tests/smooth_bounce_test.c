#include "ctest/ctest.h"
#include "smooth.h"

enum { bounce_wheels = 3, frame_us = 16667, longest = 120, half_ms = 500, finger_dev = 900, pull_from = 600, pull_moves = 200, phone_height = 774 };

static double drawn_past(void) {
    const JuiScroll *scroll = &smooth_engine.frame.scrolls[0];
    return (double)scroll->over * smooth_scale + (double)scroll->fine / (double)jui_pointer_unit;
}

static uint64_t flung_to_the_top(uint32_t scale) {
    smooth_page(scale);
    uint64_t now = smooth_flick(smooth_go_down(bounce_wheels), scale);
    for (uint32_t i = 0; i < longest && !smooth_engine.drag.springing; i++) {
        now += frame_us;
        kit_tick(&smooth_engine, now);
    }
    return now;
}

typedef struct {
    double past;
    double step;
    double most;
    uint32_t back;
} WayBack;

static WayBack one_frame_on(WayBack way) {
    double past = drawn_past();
    double step = past - way.past;
    return (WayBack){past, step, past < way.most ? past : way.most, way.back + (step > 0.0 ? 1 : 0)};
}

static bool evenly(WayBack before, WayBack after) {
    return before.step < 4.0 || smooth_size(after.step - before.step) <= 3.0;
}

static bool on_its_way(WayBack way) {
    return way.back < longest && (smooth_engine.drag.springing || way.past < 0.0);
}

static void check_way_back(ctest_t *test, uint32_t scale) {
    uint64_t now = smooth_show(flung_to_the_top(scale) + frame_us);
    WayBack way = {.past = drawn_past(), .step = -1.0, .most = drawn_past()};
    while (on_its_way(way)) {
        now = smooth_show(now);
        WayBack next = one_frame_on(way);
        CHECK(test, evenly(way, next));
        way = next;
    }
    CHECK(test, way.most < -20.0 * scale);
    CHECK(test, way.back > 20 && way.back < longest);
    CHECK(test, way.past == 0.0);
    CHECK(test, way.step <= 0.5 * scale + 0.5 && way.step >= 0.0);
}

static void a_bounce_comes_back_evenly_and_settles_without_a_jump(ctest_t *test) {
    check_way_back(test, scale_three);
    check_way_back(test, 2);
}

static double past_after(uint64_t wait) {
    uint64_t now = flung_to_the_top(scale_three) + wait;
    kit_tick(&smooth_engine, now);
    smooth_draw();
    return drawn_past();
}

static void a_bounce_goes_on_between_two_milliseconds(ctest_t *test) {
    for (uint64_t wait = 2000; wait < 12000; wait += 2000) {
        double half = (past_after(wait) + past_after(wait + half_ms + half_ms)) / 2.0;
        CHECK(test, smooth_size(past_after(wait + half_ms) - half) <= 1.0);
    }
    CHECK(test, past_after(2000) - past_after(3000) >= 2.0);
}

static uint64_t pulled_by(int32_t raw, uint64_t now) {
    smooth_touch(records_pointer_move, pull_from * jui_pointer_unit + raw, now);
    return smooth_show(now);
}

static void a_finger_past_the_edge_moves_by_single_pixels(ctest_t *test) {
    smooth_page(scale_three);
    uint64_t now = start_time + frame_us;
    smooth_touch(records_pointer_down, pull_from * jui_pointer_unit, now);
    now = pulled_by(60 * jui_pointer_unit, now);
    double past = drawn_past();
    CHECK(test, past < 0.0);
    uint32_t moved = 0;
    for (int32_t i = 1; i <= pull_moves; i++) {
        now = pulled_by((60 + i) * jui_pointer_unit, now);
        double step = past - drawn_past();
        CHECK(test, step == 0.0 || step == 1.0);
        moved += step > 0.0 ? 1 : 0;
        past -= step;
    }
    CHECK(test, moved > pull_moves / 3);
    (void)pulled_by(-20 * jui_pointer_unit, now);
    CHECK(test, smooth_engine.frame.scrolls[0].over == 0 && smooth_engine.frame.scrolls[0].offset > 0);
}

static uint64_t caught(ctest_t *test, uint32_t frames, int32_t *place) {
    uint64_t now = flung_to_the_top(scale_three);
    for (uint32_t i = 0; i < frames; i++) {
        now = smooth_show(now + frame_us) - frame_us;
    }
    now += frame_us;
    kit_tick(&smooth_engine, now);
    *place = finger_dev * jui_pointer_unit + 41;
    smooth_touch(records_pointer_down, *place, now);
    smooth_draw();
    double past = drawn_past();
    CHECK(test, past < 0.0);
    for (uint32_t i = 0; i < 4; i++) {
        now = smooth_show(now);
        CHECK(test, drawn_past() == past);
        smooth_touch(records_pointer_move, *place, now);
    }
    smooth_draw();
    CHECK(test, drawn_past() == past);
    return now;
}

static void check_catch(ctest_t *test, uint32_t frames) {
    int32_t place = 0;
    uint64_t now = caught(test, frames, &place);
    double past = drawn_past();
    for (int32_t i = 1; i <= 8; i++) {
        smooth_touch(records_pointer_move, place - i * jui_pointer_unit, now);
        now = smooth_show(now);
        CHECK(test, drawn_past() >= past && drawn_past() - past <= 1.0);
        past = drawn_past();
    }
    smooth_touch(records_pointer_up, place - 8 * jui_pointer_unit, now);
    smooth_draw();
    CHECK(test, smooth_size(drawn_past() - past) <= 1.0);
}

static void a_finger_that_catches_a_bounce_holds_the_picture(ctest_t *test) {
    for (uint32_t frames = 2; frames < 20; frames++) {
        check_catch(test, frames);
    }
}

static void a_finger_that_lifts_from_a_held_bounce_lets_it_go_on(ctest_t *test) {
    int32_t place = 0;
    uint64_t now = caught(test, 12, &place);
    double past = drawn_past();
    smooth_touch(records_pointer_up, place, now);
    smooth_draw();
    CHECK(test, drawn_past() == past);
    for (uint32_t i = 0; i < longest && past < 0.0; i++) {
        now = smooth_show(now);
        CHECK(test, drawn_past() >= past && drawn_past() - past <= 11.0);
        past = drawn_past();
    }
    CHECK(test, past == 0.0 && smooth_engine.frame.scrolls[0].offset == 0);
}

static void check_bar(ctest_t *test, uint32_t frames) {
    uint64_t now = flung_to_the_top(scale_three) + frame_us;
    for (uint32_t i = 0; i < frames; i++) {
        now = smooth_show(now);
    }
    double top = 0.0;
    double height = 0.0;
    CHECK(test, drawn_past() < 0.0 && smooth_bar(&top, &height));
    RecordsPointer src = {.phase = records_pointer_down, .pos_x = (int32_t)(view_css_width * smooth_scale - 10) * jui_pointer_unit,
                          .pos_y = (int32_t)(top + height / 2.0) * jui_pointer_unit, .buttons = 1, .time = now};
    smooth_pointer(&src);
    smooth_draw();
    CHECK(test, smooth_engine.drag.thumb && drawn_past() == 0.0);
    CHECK_EQ_U64(test, smooth_engine.frame.scrolls[0].offset, 0);
}

static void a_mouse_on_the_bar_ends_a_bounce_at_the_edge(ctest_t *test) {
    for (uint32_t frames = 2; frames < 20; frames++) {
        check_bar(test, frames);
    }
}

static void a_press_between_two_frames_holds_the_bounce_there(ctest_t *test) {
    for (uint64_t wait = half_ms; wait < frame_us; wait += half_ms) {
        uint64_t now = smooth_show(flung_to_the_top(scale_three) + frame_us) - frame_us + wait;
        smooth_touch(records_pointer_down, finger_dev * jui_pointer_unit, now);
        smooth_draw();
        double held = drawn_past();
        smooth_touch(records_pointer_move, finger_dev * jui_pointer_unit, now + 1);
        smooth_touch(records_pointer_up, finger_dev * jui_pointer_unit, now + 2);
        smooth_draw();
        CHECK(test, held < 0.0 && smooth_size(drawn_past() - held) <= 1.0);
    }
}

static void rows_that_come_above_a_pulled_list_leave_it_under_the_finger(ctest_t *test) {
    smooth_page(scale_three);
    uint64_t now = start_time + frame_us;
    smooth_touch(records_pointer_down, pull_from * jui_pointer_unit, now);
    now = pulled_by(101 * jui_pointer_unit, now);
    double card = smooth_card(0.0, false);
    CHECK(test, drawn_past() < 0.0 && smooth_engine.frame.scrolls[0].fine != 0);
    smooth_rows(first_id - 5, row_total);
    now = smooth_show(now);
    CHECK(test, smooth_size(smooth_card(card, true) - card) <= 1.0);
    now = pulled_by(101 * jui_pointer_unit, now);
    CHECK(test, smooth_size(smooth_card(card, true) - card) <= 1.0);
}

typedef struct {
    uint32_t speed;
    double height;
    double quarter_ms;
} Bounce;

typedef struct {
    double height;
    uint32_t top_ms;
    uint32_t quarter_ms;
} Flight;

static uint64_t fling_into_the_top(uint32_t speed, uint32_t extent) {
    smooth_page(scale_three);
    uint64_t now = smooth_flick(smooth_go_down(bounce_wheels), scale_three);
    JuiDrag *drag = &smooth_engine.drag;
    drag->extent = extent;
    drag->speed = (speed + 2 * smooth_engine.frame.scrolls[0].offset) * 1000;
    for (uint32_t i = 0; i < 400 && !drag->springing; i++) {
        now += 1000;
        kit_tick(&smooth_engine, now);
    }
    return now;
}

static Flight bounce_at(uint32_t speed, uint32_t extent) {
    uint64_t now = fling_into_the_top(speed, extent);
    Flight flight = {0};
    for (uint32_t i = 1; i < 600 && flight.quarter_ms == 0; i++) {
        now += 1000;
        kit_tick(&smooth_engine, now);
        smooth_draw();
        double height = -drawn_past() / (double)scale_three;
        bool higher = height > flight.height;
        flight.height = higher ? height : flight.height;
        flight.top_ms = higher ? i : flight.top_ms;
        flight.quarter_ms = height < flight.height / 4.0 ? i - flight.top_ms : 0;
    }
    return flight;
}

static void a_bounce_goes_as_high_and_as_fast_as_that_of_a_page(ctest_t *test) {
    static const Bounce known[] = {{840, 29.4, 256.0}, {1800, 61.0, 248.0}, {3000, 100.3, 245.0}};
    for (uint32_t i = 0; i < sizeof known / sizeof *known; i++) {
        Flight flight = bounce_at(known[i].speed, view_css_height);
        CHECK(test, smooth_size(flight.height / known[i].height - 1.0) < 0.08);
        CHECK(test, smooth_size((double)flight.quarter_ms / known[i].quarter_ms - 1.0) < 0.06);
    }
}

static void a_flick_of_6000_points_a_second_turns_before_the_stop(ctest_t *test) {
    Flight flight = bounce_at(6000, phone_height);
    CHECK(test, flight.height > 180.0 && flight.height < (double)phone_height * 0.3 - 20.0);
    CHECK(test, flight.top_ms > 80 && flight.top_ms < 100);
}

static void a_bounce_that_hits_the_stop_turns_in_the_next_frame(ctest_t *test) {
    double stop = (double)(phone_height * scale_three);
    for (uint32_t speed = 26000; speed <= 40000; speed += 2000) {
        uint64_t now = smooth_show(fling_into_the_top(speed, phone_height) + frame_us);
        double past = drawn_past();
        now = smooth_show(now);
        for (uint32_t i = 0; i < longest && drawn_past() < past; i++) {
            past = drawn_past();
            now = smooth_show(now);
        }
        double step = drawn_past() - past;
        CHECK(test, past >= -stop && past < 32.0 - stop && step > 0.0);
        for (uint32_t i = 0; i < 3; i++) {
            past = drawn_past();
            now = smooth_show(now);
            CHECK(test, drawn_past() - past > step && drawn_past() - past < step + 64.0);
            step = drawn_past() - past;
        }
    }
}

static void a_bounce_at_scale_1_has_whole_pixels_only(ctest_t *test) {
    uint64_t now = flung_to_the_top(1);
    for (uint32_t i = 0; i < longest && smooth_engine.drag.springing; i++) {
        now = smooth_show(now);
        CHECK_EQ_U64(test, (uint64_t)(int64_t)smooth_engine.frame.scrolls[0].fine, 0);
    }
    CHECK(test, !smooth_engine.drag.springing && smooth_engine.drag.over == 0);
}

static uint64_t bounced_for(uint32_t scale, uint32_t frames) {
    uint64_t now = flung_to_the_top(scale) + frame_us;
    for (uint32_t i = 0; i < frames; i++) {
        now = smooth_show(now);
    }
    return now;
}

static void a_press_beside_the_list_leaves_its_bounce_as_it_is(ctest_t *test) {
    int32_t below = (int32_t)(view_css_height * scale_three + 30) * jui_pointer_unit;
    for (uint32_t frames = 2; frames < 20; frames++) {
        uint64_t now = bounced_for(scale_three, frames);
        double past = drawn_past();
        smooth_touch(records_pointer_down, below, now);
        smooth_draw();
        CHECK(test, smooth_engine.drag.springing && past < 0.0 && drawn_past() == past);
    }
}

static void a_bounce_caught_at_scale_1_goes_on_by_whole_pixels(ctest_t *test) {
    for (uint32_t frames = 0; frames < 20; frames++) {
        uint64_t now = bounced_for(1, frames);
        smooth_touch(records_pointer_down, 500 * jui_pointer_unit, now);
        for (int32_t i = 1; i <= 40; i++) {
            smooth_touch(records_pointer_move, (500 - 8 * i) * jui_pointer_unit, now);
            now = smooth_show(now);
            CHECK_EQ_I64(test, smooth_engine.drag.fine, 0);
        }
    }
}

static uint64_t gone_to_the_bottom(void) {
    smooth_page(scale_three);
    smooth_rows(first_id, 20);
    uint64_t now = smooth_show(start_time + frame_us);
    for (uint32_t i = 0; i < 20; i++) {
        kit_scroll(&smooth_engine, 500, 900, 900);
        now = smooth_show(now);
    }
    return now;
}

static void the_bottom_bounces_by_single_pixels_as_the_top_does(ctest_t *test) {
    uint64_t now = gone_to_the_bottom();
    uint32_t bottom = smooth_engine.frame.scrolls[0].offset;
    int32_t from = 2000;
    smooth_touch(records_pointer_down, from * jui_pointer_unit, now);
    smooth_touch(records_pointer_move, (from - 60) * jui_pointer_unit, now);
    now = smooth_show(now);
    double past = drawn_past();
    double card = smooth_card(0.0, false);
    CHECK(test, past > 0.0);
    for (int32_t i = 1; i <= pull_moves; i++) {
        smooth_touch(records_pointer_move, (from - 60 - i) * jui_pointer_unit, now);
        now = smooth_show(now);
        double step = drawn_past() - past;
        CHECK(test, (step == 0.0 || step == 1.0) && smooth_card(card - step, true) == card - step);
        past += step;
        card -= step;
    }
    smooth_touch(records_pointer_up, (from - 60 - pull_moves) * jui_pointer_unit, now + 200 * 1000);
    for (uint32_t i = 0; i < longest && smooth_engine.drag.springing; i++) {
        now = smooth_show(now);
    }
    CHECK(test, drawn_past() == 0.0 && smooth_engine.frame.scrolls[0].offset == bottom);
}

CTEST_SUITE("smooth_bounce", { "the_bottom_bounces_by_single_pixels_as_the_top_does", the_bottom_bounces_by_single_pixels_as_the_top_does },
            { "a_press_beside_the_list_leaves_its_bounce_as_it_is", a_press_beside_the_list_leaves_its_bounce_as_it_is },
            { "a_bounce_caught_at_scale_1_goes_on_by_whole_pixels", a_bounce_caught_at_scale_1_goes_on_by_whole_pixels },
            { "a_bounce_goes_as_high_and_as_fast_as_that_of_a_page", a_bounce_goes_as_high_and_as_fast_as_that_of_a_page },
            { "a_bounce_that_hits_the_stop_turns_in_the_next_frame", a_bounce_that_hits_the_stop_turns_in_the_next_frame },
            { "a_flick_of_6000_points_a_second_turns_before_the_stop", a_flick_of_6000_points_a_second_turns_before_the_stop },
            { "a_bounce_comes_back_evenly_and_settles_without_a_jump", a_bounce_comes_back_evenly_and_settles_without_a_jump },
            { "a_bounce_goes_on_between_two_milliseconds", a_bounce_goes_on_between_two_milliseconds },
            { "a_finger_past_the_edge_moves_by_single_pixels", a_finger_past_the_edge_moves_by_single_pixels },
            { "a_finger_that_catches_a_bounce_holds_the_picture", a_finger_that_catches_a_bounce_holds_the_picture },
            { "a_finger_that_lifts_from_a_held_bounce_lets_it_go_on", a_finger_that_lifts_from_a_held_bounce_lets_it_go_on },
            { "a_mouse_on_the_bar_ends_a_bounce_at_the_edge", a_mouse_on_the_bar_ends_a_bounce_at_the_edge },
            { "a_press_between_two_frames_holds_the_bounce_there", a_press_between_two_frames_holds_the_bounce_there },
            { "rows_that_come_above_a_pulled_list_leave_it_under_the_finger", rows_that_come_above_a_pulled_list_leave_it_under_the_finger },
            { "a_bounce_at_scale_1_has_whole_pixels_only", a_bounce_at_scale_1_has_whole_pixels_only })
