#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "smooth.h"

enum { us_per_ms = 1000, drag_frames = 60, lead_in_dev = 37, glide_cap = 400, end_window = 60, slowest = 20000 };

typedef struct {
    double max_err;
    double sum_err;
    double last_actual;
    uint32_t frames;
    uint32_t still;
    uint32_t back_steps;
    uint32_t bar_back;
    int32_t max_fine;
    double rest_frac;
    double card_top;
    double bar_top;
    double bar_height;
} Metrics;

typedef struct {
    uint32_t start_speed;
    uint32_t scale;
    uint64_t origin;
} Curve;

static char report_buf[64];
static double actual_hist[glide_cap];
static double ideal_hist[glide_cap];
static double step_hist[glide_cap];

static double draw_and_measure(Metrics *metrics, double *content_dev, bool reset_card) {
    smooth_draw();
    if (!reset_card && metrics->card_top >= 0.0) {
        double moved_to = smooth_card(metrics->card_top, true);
        if (moved_to >= 0.0) {
            *content_dev += (metrics->card_top - moved_to) * smooth_way;
        }
    }
    metrics->card_top = smooth_card(0.0, false);
    double bar_top = 0.0;
    double bar_height = 0.0;
    if (smooth_bar(&bar_top, &bar_height)) {
        if (!reset_card && (bar_top - metrics->bar_top) * smooth_way < -0.001) {
            metrics->bar_back++;
        }
        metrics->bar_top = bar_top;
        metrics->bar_height = bar_height;
    }
    return metrics->card_top;
}

static void record_step(Metrics *metrics, double actual_dev, double ideal_dev, double ideal_step) {
    if (metrics->frames > 0) {
        double step = actual_dev - metrics->last_actual;
        metrics->still += step == 0.0 && ideal_step >= 1.0 ? 1u : 0u;
        metrics->back_steps += step < 0.0 && ideal_step > 0.0 ? 1u : 0u;
    }
    int32_t abs_fine = smooth_fine() < 0 ? -smooth_fine() : smooth_fine();
    metrics->max_fine = abs_fine > metrics->max_fine ? abs_fine : metrics->max_fine;
    double err = smooth_size(actual_dev - ideal_dev);
    metrics->max_err = err > metrics->max_err ? err : metrics->max_err;
    metrics->sum_err += err;
    metrics->frames++;
    metrics->last_actual = actual_dev;
}

static double curve_at(const Curve *curve, uint64_t time) {
    if (time <= curve->origin) {
        return 0.0;
    }
    uint64_t delta_us = time - curve->origin;
    uint64_t whole_ms = delta_us / us_per_ms;
    uint64_t rem_us = delta_us % us_per_ms;
    uint64_t pos = 0;
    uint32_t speed = curve->start_speed;
    for (uint64_t i = 0; i < whole_ms; i++) {
        pos += speed;
        speed = (uint32_t)((uint64_t)speed * 998u / 1000u);
        speed = speed < slowest ? slowest : speed;
    }
    double total = (double)pos + (double)speed * ((double)rem_us / (double)us_per_ms);
    return total * (double)curve->scale / (double)us_per_sec;
}

static bool metrics_smooth(const Metrics *metrics) {
    bool bounded = metrics->max_fine <= (int32_t)smooth_scale;
    bool clean = metrics->still == 0 && metrics->back_steps == 0 && metrics->bar_back == 0;
    return metrics->frames > 10 && metrics->max_err <= 0.5 && clean && metrics->rest_frac == 0.0 && bounded && smooth_fine() == 0;
}

static void check_metrics(ctest_t *test, const Metrics *metrics) {
    double mean = metrics->frames > 0 ? metrics->sum_err / (double)metrics->frames : 0.0;
    (void)snprintf(report_buf, sizeof report_buf, "n=%u m=%.2f a=%.2f s=%u b=%u bb=%u f=%d r=%.2f",
                   metrics->frames, metrics->max_err, mean, metrics->still, metrics->back_steps, metrics->bar_back, metrics->max_fine, metrics->rest_frac);
    CHECK_EQ_STR(test, metrics_smooth(metrics) ? "ok" : report_buf, "ok");
}

static int32_t rounded_units(uint32_t css_per_sec, uint32_t scale, uint64_t elapsed_us) {
    uint64_t num = (uint64_t)css_per_sec * scale * jui_pointer_unit * elapsed_us + us_per_sec / 2;
    return (int32_t)(num / us_per_sec);
}

static uint64_t drag_step_time(uint64_t anchor, uint32_t index, bool jitter) {
    if (!jitter) {
        return smooth_time(anchor, index);
    }
    uint64_t pairs = index / 2;
    uint64_t odd = index % 2;
    return anchor + pairs * 33000u + odd * 14000u;
}

static Metrics slow_drag(uint32_t css_per_sec, uint32_t offset_dev, bool jitter, uint64_t origin) {
    uint32_t scale = smooth_scale;
    Metrics metrics = {.card_top = -1.0, .bar_top = -1.0};
    int32_t base_dev = (int32_t)(drag_start_dev * scale / scale_three + offset_dev);
    uint64_t anchor_time = smooth_begin(origin, base_dev, lead_in_dev);
    int32_t anchor_units = (base_dev - smooth_way * lead_in_dev) * jui_pointer_unit;
    double actual = 0.0;
    (void)draw_and_measure(&metrics, &actual, true);
    double prev_ideal = 0.0;
    int32_t last_units = anchor_units;
    for (uint32_t i = 0; i < drag_frames; i++) {
        uint64_t now = drag_step_time(anchor_time, i, jitter);
        last_units = anchor_units - smooth_way * rounded_units(css_per_sec, scale, now - anchor_time);
        smooth_touch(records_pointer_move, last_units, now);
        kit_tick(&smooth_engine, now);
        (void)draw_and_measure(&metrics, &actual, false);
        double ideal = (double)(smooth_way * (anchor_units - last_units)) / 64.0;
        record_step(&metrics, actual, ideal, ideal - prev_ideal);
        prev_ideal = ideal;
    }
    uint64_t lift = drag_step_time(anchor_time, drag_frames, jitter) + 100000;
    smooth_touch(records_pointer_up, last_units, lift);
    kit_tick(&smooth_engine, lift);
    metrics.rest_frac = smooth_part(draw_and_measure(&metrics, &actual, false));
    return metrics;
}

static Metrics run_slow_drag(uint32_t css_per_sec, uint32_t scale, uint32_t offset_dev, bool jitter) {
    smooth_page(scale);
    return slow_drag(css_per_sec, offset_dev, jitter, start_time);
}

static void fill_tail(uint32_t count, const Metrics *whole, Metrics *tail) {
    uint32_t from = count > end_window ? count - end_window : 0;
    for (uint32_t i = from; i < count; i++) {
        record_step(tail, actual_hist[i], ideal_hist[i], step_hist[i]);
    }
    tail->rest_frac = whole->rest_frac;
    tail->bar_back = whole->bar_back;
}

static void sample_flick(uint64_t origin, bool uneven, Metrics *whole, Metrics *tail) {
    uint32_t scale = smooth_scale;
    uint64_t release = smooth_flick(origin, scale);
    double actual = 0.0;
    (void)draw_and_measure(whole, &actual, true);
    Curve curve = {smooth_engine.drag.speed, scale, release};
    double prev_ideal = 0.0;
    uint64_t now = release;
    uint32_t count = 0;
    for (uint32_t i = 1; i < glide_cap && jui_engine_gliding(&smooth_engine); i++) {
        uint64_t next = uneven ? now + (i % 2 == 0 ? 12000u : 21000u) : smooth_time(release, i);
        double ideal = curve_at(&curve, next);
        double before_actual = actual;
        kit_tick(&smooth_engine, next);
        (void)draw_and_measure(whole, &actual, false);
        if (!jui_engine_gliding(&smooth_engine)) {
            whole->back_steps += actual < before_actual || actual > before_actual + 1.0 ? 1u : 0u;
            break;
        }
        record_step(whole, actual, ideal, ideal - prev_ideal);
        actual_hist[count] = actual;
        ideal_hist[count] = ideal;
        step_hist[count++] = ideal - prev_ideal;
        prev_ideal = ideal;
        now = next;
    }
    whole->rest_frac = smooth_part(whole->card_top);
    fill_tail(count, whole, tail);
    tail->max_fine = whole->max_fine;
}

static void slow_drag_30_scale_3(ctest_t *test) {
    Metrics metrics = run_slow_drag(30, scale_three, 1, false);
    CHECK_EQ_U64(test, smooth_engine.frame.refused, 0);
    check_metrics(test, &metrics);
}
static void slow_drag_60_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(60, scale_three, 1, false); check_metrics(test, &metrics); }
static void slow_drag_120_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(120, scale_three, 2, false); check_metrics(test, &metrics); }
static void slow_drag_60_jitter_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(60, scale_three, 1, true); check_metrics(test, &metrics); }
static void slow_drag_120_jitter_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(120, scale_three, 2, true); check_metrics(test, &metrics); }
static void check_flick(ctest_t *test, uint32_t scale, bool uneven, bool end_only) {
    Metrics whole = {.card_top = -1.0, .bar_top = -1.0};
    Metrics tail = {.card_top = -1.0, .bar_top = -1.0};
    smooth_page(scale);
    sample_flick(start_time, uneven, &whole, &tail);
    check_metrics(test, end_only ? &tail : &whole);
}

static void a_flick_back_steps_evenly(ctest_t *test) {
    for (uint32_t scale = 2; scale <= scale_three; scale++) {
        Metrics whole = {.card_top = -1.0, .bar_top = -1.0};
        Metrics tail = {.card_top = -1.0, .bar_top = -1.0};
        smooth_page(scale);
        sample_flick(smooth_go_down(40), true, &whole, &tail);
        check_metrics(test, &whole);
        check_metrics(test, &tail);
    }
}

static void a_slow_drag_steps_evenly_at_scale_2(ctest_t *test) {
    static const uint32_t speeds[] = {30, 60, 120};
    for (uint32_t i = 0; i < 3; i++) {
        Metrics forth = run_slow_drag(speeds[i], 2, 1, i == 1);
        check_metrics(test, &forth);
        smooth_page(2 + i % 2);
        Metrics back = slow_drag(speeds[i], 1, i == 1, smooth_go_down(40));
        check_metrics(test, &back);
    }
}

static void flick_all_scale_3(ctest_t *test) { check_flick(test, scale_three, false, false); }
static void flick_end_scale_3(ctest_t *test) { check_flick(test, scale_three, false, true); }
static void flick_uneven_all_scale_3(ctest_t *test) { check_flick(test, scale_three, true, false); }
static void flick_uneven_end_scale_3(ctest_t *test) { check_flick(test, scale_three, true, true); }
static void flick_all_scale_2(ctest_t *test) { check_flick(test, 2, false, false); }
static void flick_end_scale_2(ctest_t *test) { check_flick(test, 2, false, true); }
static void flick_uneven_scale_2(ctest_t *test) { check_flick(test, 2, true, false); }

static void a_flick_at_scale_1_has_whole_pixels_only(ctest_t *test) {
    smooth_page(1);
    uint64_t release = smooth_flick(start_time, 1);
    for (uint32_t i = 1; i <= 20 && jui_engine_gliding(&smooth_engine); i++) {
        kit_tick(&smooth_engine, smooth_time(release, i) + i * 100);
        smooth_draw();
        CHECK(test, smooth_card(0.0, false) >= 0.0 && smooth_part(smooth_card(0.0, false)) == 0.0);
        CHECK_EQ_I64(test, smooth_engine.drag.fine, 0);
    }
}

CTEST_SUITE("smooth_scroll",
            { "slow_drag_30_scale_3", slow_drag_30_scale_3 },
            { "slow_drag_60_scale_3", slow_drag_60_scale_3 },
            { "slow_drag_120_scale_3", slow_drag_120_scale_3 },
            { "slow_drag_60_jitter_scale_3", slow_drag_60_jitter_scale_3 },
            { "slow_drag_120_jitter_scale_3", slow_drag_120_jitter_scale_3 },
            { "flick_all_scale_3", flick_all_scale_3 },
            { "flick_end_scale_3", flick_end_scale_3 },
            { "flick_uneven_all_scale_3", flick_uneven_all_scale_3 },
            { "flick_uneven_end_scale_3", flick_uneven_end_scale_3 },
            { "flick_all_scale_2", flick_all_scale_2 },
            { "flick_end_scale_2", flick_end_scale_2 },
            { "flick_uneven_scale_2", flick_uneven_scale_2 },
            { "a_flick_back_steps_evenly", a_flick_back_steps_evenly },
            { "a_slow_drag_steps_evenly_at_scale_2", a_slow_drag_steps_evenly_at_scale_2 },
            { "a_flick_at_scale_1_has_whole_pixels_only", a_flick_at_scale_1_has_whole_pixels_only })
