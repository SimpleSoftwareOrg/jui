#include <stdio.h>
#include <string.h>

#include "core/draw/draw.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme_axes.h"

enum {
    slot_root = 0,
    slot_card,
    slot_col,
    slot_title,
    slot_body,
    slot_row,
    slot_icon,
    slot_button,
    slot_button_text,
    row_total = 120,
    view_css_width = 390,
    view_css_height = 844,
    scale_three = 3,
    atlas_side = 512,
    instance_cap = 2048,
    frame_hz = 60,
    us_per_sec = 1000000,
    us_per_ms = 1000,
    start_time = 1000000,
    drag_frames = 60,
    flick_moves = 6,
    flick_step_dev = 75,
    drag_start_dev = 1800,
    lead_in_dev = 37,
    glide_cap = 400,
    end_window = 60
};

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

static JuiEngine engine;
static JuiDrawing drawing;
static struct text_atlas atlas;
static struct render_instance storage[instance_cap];
static char path_buf[48];
static char text_buf[48];
static char report_buf[64];
static uint32_t pointer_seq = 10000;
static uint32_t active_scale = scale_three;
static double actual_hist[glide_cap];
static double ideal_hist[glide_cap];
static double step_hist[glide_cap];

static double abs_val(double value) {
    return value < 0.0 ? -value : value;
}

static uint64_t frame_time(uint64_t origin, uint32_t index) {
    return origin + (uint64_t)index * us_per_sec / frame_hz;
}

static void set_viewport(uint32_t scale) {
    static _Alignas(8) uint8_t buffer[128];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, pointer_seq++);
    RecordsViewport *record = records_writer_start(&writer, records_kind_viewport, 0);
    record->width = view_css_width * scale;
    record->height = view_css_height * scale;
    record->scale = scale * jui_scale_unit;
    (void)kit_raw(&engine, buffer, records_writer_finish(&writer));
    active_scale = scale;
}

static void send_pointer_raw(const RecordsPointer *src) {
    static _Alignas(8) uint8_t buffer[128];
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, pointer_seq++);
    RecordsPointer *record = records_writer_start(&writer, records_kind_pointer, 0);
    RecordsHeader header = record->header;
    *record = *src;
    record->header = header;
    (void)kit_raw(&engine, buffer, records_writer_finish(&writer));
}

static void send_touch_dev(uint32_t phase, int32_t pos_y_units, uint64_t time) {
    uint32_t buttons = (uint32_t)records_button_touch | (phase == records_pointer_up ? 0u : 1u);
    RecordsPointer src = {.phase = phase, .pos_x = (int32_t)(view_css_width * active_scale / 2) * jui_pointer_unit,
                          .pos_y = pos_y_units, .buttons = buttons, .time = time};
    send_pointer_raw(&src);
}

static void build_card(void) {
    static const uint32_t col_kids[] = {slot_title, slot_body, slot_row};
    static const uint32_t row_kids[] = {slot_icon, slot_button};
    kit_component(&engine, slot_card, "card", "Card");
    kit_child_at(&engine, slot_card, "child", slot_col);
    kit_component(&engine, slot_col, "col", "Column");
    kit_children(&engine, slot_col, col_kids, 3);
    kit_component(&engine, slot_title, "title", "Text");
    kit_bound(&engine, slot_title, "text", "title");
    kit_component(&engine, slot_body, "body", "Text");
    kit_bound(&engine, slot_body, "text", "body");
    kit_component(&engine, slot_row, "row", "Row");
    kit_children(&engine, slot_row, row_kids, 2);
    kit_component(&engine, slot_icon, "icon", "Icon");
    kit_text(&engine, slot_icon, "name", "info");
    kit_component(&engine, slot_button, "btn", "Button");
    kit_child_at(&engine, slot_button, "child", slot_button_text);
    kit_component(&engine, slot_button_text, "btn_t", "Text");
    kit_text(&engine, slot_button_text, "text", "Open");
}

static void build_page(uint32_t scale) {
    jui_engine_init(&engine);
    (void)jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    kit_create(&engine);
    set_viewport(scale);
    kit_preferences(&engine, records_motion_full, records_scroll_ios);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_card, "/items");
    build_card();
    for (uint32_t i = 0; i < row_total; i++) {
        snprintf(path_buf, sizeof path_buf, "/items/%u/title", i);
        snprintf(text_buf, sizeof text_buf, "Row title number %u", i);
        kit_data_text(&engine, path_buf, text_buf);
        snprintf(path_buf, sizeof path_buf, "/items/%u/body", i);
        kit_data_text(&engine, path_buf, "Detail line for this card");
    }
    text_atlas_reset(&atlas, NULL, atlas_side);
    jui_draw_open(&drawing, &atlas);
    kit_tick(&engine, start_time);
    jui_engine_frame(&engine);
    (void)jui_draw_frame(&drawing, &engine, storage, instance_cap);
}

static bool is_card_box(const struct render_instance *item) {
    float min_w = (float)(view_css_width * active_scale) * 0.8f;
    float max_w = (float)(view_css_width * active_scale) * 1.01f;
    float min_h = (float)(60 * active_scale);
    float max_h = (float)(260 * active_scale);
    bool box = item->params[render_param_kind] == (float)render_kind_box;
    return box && item->rect[render_width] >= min_w && item->rect[render_width] <= max_w &&
           item->rect[render_height] >= min_h && item->rect[render_height] <= max_h;
}

static bool is_bar_box(const struct render_instance *item) {
    float edge = (float)(view_css_width * active_scale) - (float)(20 * active_scale);
    float max_w = (float)(20 * active_scale);
    float min_h = (float)(20 * active_scale);
    bool box = item->params[render_param_kind] == (float)render_kind_box;
    return box && item->rect[render_left] >= edge && item->rect[render_width] <= max_w && item->rect[render_height] >= min_h;
}

static double card_top_in_view(double previous, bool has_prev) {
    double best = -1.0;
    double best_dist = 1e9;
    double middle = (double)(view_css_height * active_scale / 2);
    for (uint32_t i = 0; i < drawing.list.count; i++) {
        const struct render_instance *item = &storage[i];
        if (!is_card_box(item)) {
            continue;
        }
        double top = (double)item->rect[render_top];
        double dist = has_prev ? abs_val(top - previous) : abs_val(top - middle);
        if (dist < best_dist) {
            best_dist = dist;
            best = top;
        }
    }
    return best;
}

static bool find_bar(double *top_out, double *height_out) {
    for (uint32_t i = drawing.list.count; i > 0; i--) {
        if (is_bar_box(&storage[i - 1])) {
            *top_out = (double)storage[i - 1].rect[render_top];
            *height_out = (double)storage[i - 1].rect[render_height];
            return true;
        }
    }
    return false;
}

static double draw_and_measure(Metrics *metrics, double *content_dev, bool reset_card) {
    jui_engine_frame(&engine);
    (void)jui_draw_frame(&drawing, &engine, storage, instance_cap);
    if (!reset_card && metrics->card_top >= 0.0) {
        double moved_to = card_top_in_view(metrics->card_top, true);
        if (moved_to >= 0.0) {
            *content_dev += metrics->card_top - moved_to;
        }
    }
    metrics->card_top = card_top_in_view(0.0, false);
    double bar_top = 0.0;
    double bar_height = 0.0;
    if (find_bar(&bar_top, &bar_height)) {
        if (!reset_card && bar_top + 0.001 < metrics->bar_top) {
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
    int32_t abs_fine = engine.scroll_dev < 0 ? -engine.scroll_dev : engine.scroll_dev;
    metrics->max_fine = abs_fine > metrics->max_fine ? abs_fine : metrics->max_fine;
    double err = abs_val(actual_dev - ideal_dev);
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
    }
    double total = (double)pos + (double)speed * ((double)rem_us / (double)us_per_ms);
    return total * (double)curve->scale / (double)us_per_sec;
}

static double frac_of(double value) {
    double rem = abs_val(value);
    while (rem >= 100.0) {
        rem -= 100.0;
    }
    while (rem >= 1.0) {
        rem -= 1.0;
    }
    return rem > 0.5 ? 1.0 - rem : rem;
}

static bool metrics_smooth(const Metrics *metrics) {
    bool bounded = metrics->max_fine < (int32_t)active_scale || active_scale <= 1;
    bool clean = metrics->still == 0 && metrics->back_steps == 0 && metrics->bar_back == 0;
    return metrics->frames > 10 && metrics->max_err <= 0.5 && clean && metrics->rest_frac == 0.0 && bounded && engine.scroll_dev == 0;
}

static void check_metrics(ctest_t *test, const Metrics *metrics) {
    double mean = metrics->frames > 0 ? metrics->sum_err / (double)metrics->frames : 0.0;
    (void)snprintf(report_buf, sizeof report_buf, "n=%u m=%.2f a=%.2f s=%u b=%u bb=%u f=%d r=%.2f",
                   metrics->frames, metrics->max_err, mean, metrics->still, metrics->back_steps, metrics->bar_back, metrics->max_fine, metrics->rest_frac);
    CHECK_EQ_STR(test, metrics_smooth(metrics) ? "ok" : report_buf, "ok");
}

static uint64_t begin_drag(uint64_t origin, int32_t start_dev, int32_t lead_dev) {
    send_touch_dev(records_pointer_down, start_dev * jui_pointer_unit, origin);
    kit_tick(&engine, origin);
    jui_engine_frame(&engine);
    uint64_t step_time = frame_time(origin, 1);
    send_touch_dev(records_pointer_move, (start_dev - lead_dev) * jui_pointer_unit, step_time);
    kit_tick(&engine, step_time);
    return step_time;
}

static int32_t rounded_units(uint32_t css_per_sec, uint32_t scale, uint64_t elapsed_us) {
    uint64_t num = (uint64_t)css_per_sec * scale * jui_pointer_unit * elapsed_us + us_per_sec / 2;
    return (int32_t)(num / us_per_sec);
}

static uint64_t drag_step_time(uint64_t anchor, uint32_t index, bool jitter) {
    if (!jitter) {
        return frame_time(anchor, index);
    }
    uint64_t pairs = index / 2;
    uint64_t odd = index % 2;
    return anchor + pairs * 33000u + odd * 14000u;
}

static Metrics run_slow_drag(uint32_t css_per_sec, uint32_t scale, uint32_t offset_dev, bool jitter) {
    build_page(scale);
    Metrics metrics = {.card_top = -1.0, .bar_top = -1.0};
    int32_t base_dev = (int32_t)(drag_start_dev * scale / scale_three + offset_dev);
    uint64_t anchor_time = begin_drag(start_time, base_dev, lead_in_dev);
    int32_t anchor_units = (base_dev - lead_in_dev) * jui_pointer_unit;
    double actual = 0.0;
    (void)draw_and_measure(&metrics, &actual, true);
    double prev_ideal = 0.0;
    int32_t last_units = anchor_units;
    for (uint32_t i = 0; i < drag_frames; i++) {
        uint64_t now = drag_step_time(anchor_time, i, jitter);
        last_units = anchor_units - rounded_units(css_per_sec, scale, now - anchor_time);
        send_touch_dev(records_pointer_move, last_units, now);
        kit_tick(&engine, now);
        (void)draw_and_measure(&metrics, &actual, false);
        double ideal = (double)(css_per_sec * scale) * (double)(now - anchor_time) / (double)us_per_sec;
        record_step(&metrics, actual, ideal, ideal - prev_ideal);
        prev_ideal = ideal;
    }
    uint64_t lift = drag_step_time(anchor_time, drag_frames, jitter) + 100000;
    send_touch_dev(records_pointer_up, last_units, lift);
    kit_tick(&engine, lift);
    metrics.rest_frac = frac_of(draw_and_measure(&metrics, &actual, false));
    return metrics;
}

static uint64_t perform_flick(uint64_t origin, uint32_t scale) {
    int32_t start_dev = (int32_t)(drag_start_dev * scale / scale_three);
    send_touch_dev(records_pointer_down, start_dev * jui_pointer_unit, origin);
    kit_tick(&engine, origin);
    jui_engine_frame(&engine);
    int32_t step = (int32_t)(flick_step_dev * scale / scale_three);
    uint64_t now = origin;
    for (uint32_t i = 1; i <= flick_moves; i++) {
        now = frame_time(origin, i);
        send_touch_dev(records_pointer_move, (start_dev - (int32_t)i * step) * jui_pointer_unit, now);
        kit_tick(&engine, now);
        jui_engine_frame(&engine);
    }
    send_touch_dev(records_pointer_up, (start_dev - flick_moves * step) * jui_pointer_unit, now);
    return now;
}

static void fill_tail(uint32_t count, const Metrics *whole, Metrics *tail) {
    uint32_t from = count > end_window ? count - end_window : 0;
    for (uint32_t i = from; i < count; i++) {
        record_step(tail, actual_hist[i], ideal_hist[i], step_hist[i]);
    }
    tail->rest_frac = whole->rest_frac;
    tail->bar_back = whole->bar_back;
}

static void sample_flick(uint32_t scale, bool uneven, Metrics *whole, Metrics *tail) {
    build_page(scale);
    uint64_t release = perform_flick(start_time, scale);
    double actual = 0.0;
    (void)draw_and_measure(whole, &actual, true);
    Curve curve = {engine.drag.speed, scale, release};
    double prev_ideal = 0.0;
    uint64_t now = release;
    uint32_t count = 0;
    for (uint32_t i = 1; i < glide_cap && jui_engine_gliding(&engine); i++) {
        uint64_t next = uneven ? now + (i % 2 == 0 ? 12000u : 21000u) : frame_time(release, i);
        double ideal = curve_at(&curve, next);
        double before_actual = actual;
        kit_tick(&engine, next);
        (void)draw_and_measure(whole, &actual, false);
        if (!jui_engine_gliding(&engine)) {
            whole->back_steps += actual < before_actual ? 1u : 0u;
            break;
        }
        record_step(whole, actual, ideal, ideal - prev_ideal);
        actual_hist[count] = actual;
        ideal_hist[count] = ideal;
        step_hist[count++] = ideal - prev_ideal;
        prev_ideal = ideal;
        now = next;
    }
    whole->rest_frac = frac_of(whole->card_top);
    fill_tail(count, whole, tail);
    tail->max_fine = whole->max_fine;
}

static void slow_drag_30_scale_3(ctest_t *test) {
    Metrics metrics = run_slow_drag(30, scale_three, 1, false);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    check_metrics(test, &metrics);
}
static void slow_drag_60_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(60, scale_three, 1, false); check_metrics(test, &metrics); }
static void slow_drag_120_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(120, scale_three, 2, false); check_metrics(test, &metrics); }
static void slow_drag_60_jitter_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(60, scale_three, 1, true); check_metrics(test, &metrics); }
static void slow_drag_120_jitter_scale_3(ctest_t *test) { Metrics metrics = run_slow_drag(120, scale_three, 2, true); check_metrics(test, &metrics); }
static void check_flick(ctest_t *test, uint32_t scale, bool uneven, bool end_only) {
    Metrics whole = {.card_top = -1.0, .bar_top = -1.0};
    Metrics tail = {.card_top = -1.0, .bar_top = -1.0};
    sample_flick(scale, uneven, &whole, &tail);
    check_metrics(test, end_only ? &tail : &whole);
}

static void flick_all_scale_3(ctest_t *test) { check_flick(test, scale_three, false, false); }
static void flick_end_scale_3(ctest_t *test) { check_flick(test, scale_three, false, true); }
static void flick_uneven_all_scale_3(ctest_t *test) { check_flick(test, scale_three, true, false); }
static void flick_uneven_end_scale_3(ctest_t *test) { check_flick(test, scale_three, true, true); }
static void flick_all_scale_2(ctest_t *test) { check_flick(test, 2, false, false); }
static void flick_end_scale_2(ctest_t *test) { check_flick(test, 2, false, true); }
static void flick_uneven_scale_2(ctest_t *test) { check_flick(test, 2, true, false); }

static void send_wheel(uint64_t time) {
    RecordsPointer src = {.phase = records_pointer_scroll, .pos_x = 195 * 3 * jui_pointer_unit,
                          .pos_y = 400 * 3 * jui_pointer_unit, .delta_y = 60 * 3 * jui_pointer_unit, .time = time};
    send_pointer_raw(&src);
}

static void flick_scale_1_unchanged(ctest_t *test) {
    build_page(1);
    uint64_t release = perform_flick(start_time, 1);
    for (uint32_t i = 1; i <= 20 && jui_engine_gliding(&engine); i++) {
        kit_tick(&engine, frame_time(release, i));
        jui_engine_frame(&engine);
        (void)jui_draw_frame(&drawing, &engine, storage, instance_cap);
        CHECK_EQ_I64(test, engine.scroll_dev, 0);
    }
}

static void send_thumb_down(ctest_t *test, uint64_t time) {
    double bar_top = 0.0;
    double bar_height = 0.0;
    CHECK(test, find_bar(&bar_top, &bar_height));
    RecordsPointer src = {.phase = records_pointer_down, .pos_x = (int32_t)(view_css_width * active_scale - 10) * jui_pointer_unit,
                          .pos_y = (int32_t)(bar_top + bar_height / 2.0) * jui_pointer_unit,
                          .buttons = (uint32_t)records_button_touch | 1u, .time = time};
    send_pointer_raw(&src);
}

static uint64_t seek_fine(ctest_t *test, uint32_t profile) {
    build_page(scale_three);
    kit_preferences(&engine, records_motion_full, profile);
    uint64_t release = perform_flick(start_time, scale_three);
    uint64_t now = release;
    for (uint32_t i = 1; i < 40 && engine.scroll_dev == 0; i++) {
        now = release + (uint64_t)i * 15900u;
        kit_tick(&engine, now);
        jui_engine_frame(&engine);
        CHECK(test, engine.scroll_dev > -3 && engine.scroll_dev < 3);
    }
    return now;
}

static void fine_cleared_on_wheel_and_scale(ctest_t *test) {
    uint64_t now = seek_fine(test, records_scroll_ios);
    CHECK(test, engine.scroll_dev != 0);
    (void)jui_draw_frame(&drawing, &engine, storage, instance_cap);
    double shifted = card_top_in_view(0.0, false);
    int32_t dev = engine.scroll_dev;
    set_viewport(1);
    CHECK_EQ_I64(test, engine.scroll_dev, 0);
    set_viewport(scale_three);
    CHECK_EQ_I64(test, engine.scroll_dev, 0);
    jui_engine_frame(&engine);
    (void)jui_draw_frame(&drawing, &engine, storage, instance_cap);
    CHECK(test, abs_val((card_top_in_view(0.0, false) - shifted) - (double)dev) <= 0.01);
    now = seek_fine(test, records_scroll_ios);
    (void)jui_draw_frame(&drawing, &engine, storage, instance_cap);
    send_thumb_down(test, now + 16000);
    kit_tick(&engine, now + 16000 + jui_scroll_bar_hold_us);
    jui_engine_frame(&engine);
    CHECK(test, engine.drag.thumb && engine.scroll_dev == 0);
    now = seek_fine(test, records_scroll_ios);
    send_wheel(now + 16000);
    CHECK_EQ_I64(test, engine.scroll_dev, 0);
    now = seek_fine(test, records_scroll_android);
    CHECK(test, engine.scroll_dev != 0);
    for (uint32_t i = 1; i < glide_cap && jui_engine_gliding(&engine); i++) {
        kit_tick(&engine, frame_time(now, i));
    }
    CHECK_EQ_I64(test, engine.scroll_dev, 0);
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
            { "flick_scale_1_unchanged", flick_scale_1_unchanged },
            { "fine_cleared_on_wheel_and_scale", fine_cleared_on_wheel_and_scale })
