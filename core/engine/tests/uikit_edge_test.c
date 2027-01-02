#include "ctest/ctest.h"
#include "smooth.h"

enum {
    release_us = 16667,
    us_per_ms = 1000,
    pull_from = 100,
    finger_slop = 10,
    bands_most = 5,
    ticks_most = 1200,
    view_phone = 690,
    view_tall = 900,
    view_low = 300,
    thrown_raw = 87,
    near_end = 100
};

static const double step_gain = 91.0 / 90.0;
static const double decay = 0.0020020027;

typedef struct {
    double raw;
    double shown;
} Band;

typedef struct {
    uint32_t extent;
    Band bands[bands_most];
} View;

typedef struct {
    double speed;
    double peak;
    uint32_t back_ms;
} Hit;

typedef struct {
    double after_ms;
    double place;
} Place;

static double past_end(void) {
    const JuiScroll *scroll = &smooth_engine.frame.scrolls[0];
    return -((double)scroll->over + (double)scroll->fine / (double)jui_pointer_unit / (double)smooth_scale);
}

static void move_finger(uint32_t phase, double place, uint64_t now) {
    smooth_touch(phase, (int32_t)(place * (double)(scale_three * jui_pointer_unit)), now);
    jui_engine_frame(&smooth_engine);
}

static void press_in(uint32_t extent) {
    smooth_page(scale_three);
    move_finger(records_pointer_down, pull_from, start_time);
    smooth_engine.drag.extent = extent;
}

static void a_pulled_list_gives_way_as_in_uikit(ctest_t *test) {
    static const View views[] = {
        {view_phone, {{10, 5.33}, {50, 26.33}, {90, 46.33}, {140, 69.33}, {190, 90.67}}},
        {view_tall, {{10, 5.33}, {90, 47.0}, {190, 93.67}, {290, 135.33}, {390, 173.33}}},
        {view_low, {{10, 5.33}, {50, 25.33}, {90, 42.33}, {140, 61.33}, {190, 77.67}}},
    };
    for (uint32_t i = 0; i < sizeof views / sizeof views[0]; i++) {
        press_in(views[i].extent);
        for (uint32_t step = 0; step < bands_most; step++) {
            move_finger(records_pointer_move, (double)(pull_from + finger_slop) + views[i].bands[step].raw, start_time + (step + 1) * release_us);
            CHECK(test, smooth_size(past_end() - views[i].bands[step].shown) <= 0.5);
        }
    }
}

static uint64_t glide_to_the_top(uint32_t extent, double speed, uint32_t left) {
    smooth_page(scale_three);
    uint64_t now = smooth_flick(smooth_go_down(3), scale_three);
    JuiDrag *drag = &smooth_engine.drag;
    drag->extent = extent;
    while (smooth_engine.frame.scrolls[0].offset > left && drag->gliding) {
        drag->speed = speed > 0.0 ? (uint32_t)(speed * (double)us_per_sec) : drag->speed;
        now += us_per_ms;
        kit_tick(&smooth_engine, now);
        jui_engine_frame(&smooth_engine);
    }
    drag->speed = (uint32_t)(speed * (double)us_per_sec);
    return now;
}

static void a_glide_that_hits_the_end_bounces_as_in_uikit(ctest_t *test) {
    static const Hit hits[] = {{0.98, 32.67, 669}, {3.98, 132.67, 819}, {9.98, 333.0, 919}};
    for (uint32_t i = 0; i < sizeof hits / sizeof hits[0]; i++) {
        uint64_t now = glide_to_the_top(view_phone, hits[i].speed, 0);
        double peak = 0.0;
        uint32_t ticks = 0;
        for (bool gone = false; ticks < ticks_most && !(gone && past_end() == 0.0); ticks++) {
            kit_tick(&smooth_engine, now += us_per_ms);
            jui_engine_frame(&smooth_engine);
            peak = past_end() > peak ? past_end() : peak;
            gone = gone || peak > 1.0;
        }
        CHECK(test, smooth_size(peak - hits[i].peak) <= 1.5);
        CHECK(test, ticks + 20 >= hits[i].back_ms && ticks <= hits[i].back_ms + 20);
    }
}

static void a_finger_that_lifts_before_the_end_bounces_as_in_uikit(ctest_t *test) {
    static const Place places[] = {{44, 55.0}, {60, 91.67}, {77, 114.67}, {110, 132.67}, {144, 129.0}, {210, 97.67}, {310, 50.67}, {410, 23.0}, {510, 9.67}};
    uint64_t lift = glide_to_the_top(view_phone, 4.2, 110);
    for (uint32_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        kit_tick(&smooth_engine, lift + (uint64_t)(places[i].after_ms * (double)us_per_ms));
        jui_engine_frame(&smooth_engine);
        CHECK(test, smooth_size(past_end() - places[i].place) <= 4.5);
    }
}

static double spring_speed_after(double pull, double speed, uint32_t view) {
    press_in(view);
    uint64_t now = start_time;
    double step = speed * (double)release_us / (double)us_per_ms;
    double lifted = (double)(pull_from + finger_slop) + pull;
    for (uint32_t i = 0; i <= 4; i++) {
        move_finger(records_pointer_move, lifted + step * ((double)i - 4.0), now += release_us);
    }
    move_finger(records_pointer_up, lifted, now);
    return -(double)smooth_engine.drag.spring_speed / ((double)us_per_sec * (double)us_per_ms) / step_gain;
}

static void a_finger_that_lifts_past_the_end_lets_it_spring_as_in_uikit(ctest_t *test) {
    static const Hit lifts[] = {{0.6, 46.33, 90}, {0.6, 93.67, 190}, {0.6, 173.33, 390}, {2.0, 93.67, 190}};
    static const double starts[] = {0.137, -0.337, -1.133, 1.063};
    for (uint32_t i = 0; i < sizeof lifts / sizeof lifts[0]; i++) {
        CHECK(test, smooth_size(spring_speed_after(lifts[i].back_ms, lifts[i].speed, view_tall) - starts[i]) <= 0.01);
        CHECK(test, smooth_engine.drag.springing && smooth_size(past_end() - lifts[i].peak) <= 1.0);
    }
}

static void a_list_thrown_back_in_glides_on_as_in_uikit(ctest_t *test) {
    static const Place places[] = {{1.7, 43.0}, {18, 28.33}, {35, 17.33}, {52, 9.0}, {68, 3.33},
                                   {85, -1.0}, {102, -4.33}, {202, -23.33}, {302, -39.0}, {502, -62.0}, {2500, -104.0}};
    (void)spring_speed_after(thrown_raw, -0.6, view_phone);
    kit_tick(&smooth_engine, start_time + 5u * release_us);
    uint64_t lift = start_time + 5u * release_us;
    for (uint32_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        while (smooth_engine.clock < lift + (uint64_t)(places[i].after_ms * (double)us_per_ms)) {
            kit_tick(&smooth_engine, smooth_engine.clock + 100);
        }
        jui_engine_frame(&smooth_engine);
        CHECK(test, smooth_size(past_end() - (double)smooth_engine.frame.scrolls[0].offset - places[i].place) <= 1.0);
    }
    CHECK(test, !smooth_engine.drag.gliding && !smooth_engine.drag.springing);
}

static void a_bounce_never_has_the_gain(ctest_t *test) {
    uint64_t lift = glide_to_the_top(view_phone, 2.4, near_end);
    double left_speed = 2.4 - decay * (321.0 - (double)smooth_engine.frame.scrolls[0].offset) / 2.979;
    smooth_engine.drag.speed = (uint32_t)(left_speed * 2979.0 * (double)us_per_ms);
    smooth_engine.drag.gain = 2979;
    double peak = 0.0;
    for (uint32_t i = 1; i <= ticks_most; i++) {
        kit_tick(&smooth_engine, lift + (uint64_t)i * us_per_ms);
        jui_engine_frame(&smooth_engine);
        peak = past_end() > peak ? past_end() : peak;
    }
    CHECK(test, smooth_size(peak - 73.33) <= 1.0);
}

static void view_of(uint32_t height) {
    smooth_page(1);
    kit_viewport(&smooth_engine, view_css_width, height);
    jui_engine_frame(&smooth_engine);
}

static uint64_t bounce_to_its_stop(void) {
    uint64_t now = start_time;
    JuiDrag *drag = &smooth_engine.drag;
    smooth_touch(records_pointer_down, 10 * jui_pointer_unit, now);
    for (int32_t i = 1; i <= 3; i++) {
        now += release_us;
        smooth_touch(records_pointer_move, (10 + i * 30) * jui_pointer_unit, now);
    }
    smooth_touch(records_pointer_up, 100 * jui_pointer_unit, now);
    for (uint32_t i = 0; i < ticks_most && drag->over != -(int32_t)drag->extent; i++) {
        drag->spring_speed = -(int64_t)drag->extent * us_per_sec * us_per_ms;
        kit_tick(&smooth_engine, now += us_per_ms);
    }
    return now;
}

static void a_bounce_caught_at_its_stop_goes_on_from_there(ctest_t *test) {
    static const uint32_t heights[] = {160, 200, view_phone, view_tall, 2000, 4000};
    for (uint32_t i = 0; i < sizeof heights / sizeof heights[0]; i++) {
        view_of(heights[i]);
        uint64_t now = bounce_to_its_stop();
        jui_engine_frame(&smooth_engine);
        double height = (double)heights[i];
        CHECK(test, past_end() == height);
        smooth_touch(records_pointer_down, 100 * jui_pointer_unit, now);
        for (int32_t step = 1; step <= 40; step++) {
            now += us_per_ms;
            smooth_touch(records_pointer_move, (100 - step) * jui_pointer_unit, now);
            jui_engine_frame(&smooth_engine);
            CHECK(test, past_end() <= height && past_end() >= height - 1.0 - height / 3000.0);
        }
        CHECK(test, smooth_engine.drag.dragging);
        smooth_touch(records_pointer_up, 60 * jui_pointer_unit, now);
        CHECK(test, smooth_engine.drag.springing);
    }
}

CTEST_SUITE("uikit_edge",
           { "a_bounce_caught_at_its_stop_goes_on_from_there", a_bounce_caught_at_its_stop_goes_on_from_there },
           { "a_list_thrown_back_in_glides_on_as_in_uikit", a_list_thrown_back_in_glides_on_as_in_uikit },
           { "a_bounce_never_has_the_gain", a_bounce_never_has_the_gain },
           { "a_pulled_list_gives_way_as_in_uikit", a_pulled_list_gives_way_as_in_uikit },
           { "a_glide_that_hits_the_end_bounces_as_in_uikit", a_glide_that_hits_the_end_bounces_as_in_uikit },
           { "a_finger_that_lifts_before_the_end_bounces_as_in_uikit", a_finger_that_lifts_before_the_end_bounces_as_in_uikit },
           { "a_finger_that_lifts_past_the_end_lets_it_spring_as_in_uikit", a_finger_that_lifts_past_the_end_lets_it_spring_as_in_uikit })
