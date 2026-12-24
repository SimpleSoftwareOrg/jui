#ifdef JUI_FRAME_COST
#define _POSIX_C_SOURCE 200809L
#endif
#include "tools/frame_cost/src/bench.h"

#ifdef JUI_FRAME_COST
#include "core/engine/src/frame_cost.h"
extern uint32_t jui_frame_coordinate_overflows;
#endif

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core/draw/cpu.h"
#include "core/engine/engine.h"
#include "core/host/host.h"
#include "records/records.h"
#include "render/raster/raster.h"
#include "tools/scenario/fonts/fonts.h"

#ifdef JUI_FRAME_COST
bool frame_cost_setup_surface(JuiEngine *engine);
bool frame_cost_setup_viewport(JuiEngine *engine, uint32_t width, uint32_t height);
bool frame_cost_build_tree(JuiEngine *engine, uint32_t target_nodes);
bool frame_cost_build_tall_tree(JuiEngine *engine);
bool frame_cost_send_tab(JuiEngine *engine);
bool frame_cost_send_move(JuiEngine *engine, SdkPoint point);
#endif

bool frame_cost_counts_ok(uint32_t refused, uint32_t overflows) {
    return refused == 0 && overflows == 0;
}

#ifdef JUI_FRAME_COST

#include <stdio.h>

enum {
    viewport_width = 480,
    viewport_height = 640,
    max_frames = 128,
    instance_cap = 65536,
    start_points = 8,
    halves = 2,
    ns_per_sec = 1000000000
};

typedef struct {
    uint64_t build_ns[max_frames];
    uint64_t constrain_ns[max_frames];
    uint64_t measure_ns[max_frames];
    uint64_t paint_ns[max_frames];
    uint64_t tab_ns[max_frames];
    uint64_t hit_ns[max_frames];
    uint64_t raster_ns[max_frames];
    uint64_t frame_ns[max_frames];
    uint64_t total_ns[max_frames];
    uint64_t rebuilds[max_frames];
    uint32_t tab_calls[max_frames];
    uint32_t hit_calls[max_frames];
} Samples;

static JuiEngine engine;
static JuiDrawing drawing;
static struct render_instance instances[instance_cap];
static uint8_t pixels[viewport_width * viewport_height * raster_pixel_bytes];
static Samples samples;
static uint32_t saved_state[jui_row_cap];
static JuiFocus saved_focus;

static uint64_t now_ns(void) {
    struct timespec moment;
    if (clock_gettime(CLOCK_MONOTONIC, &moment) != 0) {
        (void)fprintf(stderr, "frame_cost: CLOCK_MONOTONIC failed\n");
        exit(EXIT_FAILURE);
    }
    return (uint64_t)moment.tv_sec * ns_per_sec + (uint64_t)moment.tv_nsec;
}

static int cmp_u64(const void *left, const void *right) {
    uint64_t first = *(const uint64_t *)left;
    uint64_t second = *(const uint64_t *)right;
    return (first > second) - (first < second);
}

static uint64_t median_of(uint64_t *values, uint32_t count) {
    qsort(values, count, sizeof values[0], cmp_u64);
    return values[count / halves];
}

static uint64_t max_of(const uint64_t *values, uint32_t count) {
    uint64_t highest = 0;
    for (uint32_t i = 0; i < count; i++) {
        highest = values[i] > highest ? values[i] : highest;
    }
    return highest;
}

static uint32_t min_u32_of(const uint32_t *values, uint32_t count) {
    uint32_t least = UINT32_MAX;
    for (uint32_t i = 0; i < count; i++) {
        least = values[i] < least ? values[i] : least;
    }
    return least;
}

static uint32_t max_u32_of(const uint32_t *values, uint32_t count) {
    uint32_t highest = 0;
    for (uint32_t i = 0; i < count; i++) {
        highest = values[i] > highest ? values[i] : highest;
    }
    return highest;
}

static bool raster_cpu(struct raster_rows *rows) {
    struct render_atlas view = jui_draw_cpu_view();
    if (!jui_draw_settle(&drawing, &engine, instances, instance_cap)) {
        return false;
    }
    raster_rows(&drawing.list, &view, rows);
    return true;
}

static void record_frame_cost(uint32_t index, uint64_t raster_span) {
    const JuiFrameCost *cost = jui_frame_cost_state();
    samples.build_ns[index] = cost->build_ns;
    samples.constrain_ns[index] = cost->constrain_ns;
    samples.measure_ns[index] = cost->measure_ns;
    samples.paint_ns[index] = cost->paint_ns;
    samples.raster_ns[index] = raster_span;
    samples.frame_ns[index] = cost->frame_ns;
    samples.rebuilds[index] = cost->rebuilds;
}

static void add_issues(FrameCostReport *report) {
    const JuiFrameCost *cost = jui_frame_cost_state();
    if (engine.frame.refused > report->refused) {
        report->refused = engine.frame.refused;
    }
    if (jui_frame_coordinate_overflows > report->coordinates) {
        report->coordinates = jui_frame_coordinate_overflows;
    }
    report->overflows += cost->overflows;
    report->clock_failures += cost->clock_failures;
}

static uint32_t spread_index(uint32_t step, uint32_t total, uint32_t offset) {
    uint64_t base = (uint64_t)step * total / start_points + offset;
    return (uint32_t)(base % total);
}

static SdkPoint target_center(const JuiTarget *target) {
    uint32_t left = sdk_left(target->rect.point) + sdk_width(target->rect.size) / halves;
    uint32_t top = sdk_top(target->rect.point) + sdk_height(target->rect.size) / halves;
    return sdk_point(left, top);
}

static void save_state(void) {
    memcpy(saved_state, engine.tables.state, sizeof saved_state);
    saved_focus = engine.focus;
}

static void restore_state(void) {
    memcpy(engine.tables.state, saved_state, sizeof saved_state);
    engine.focus = saved_focus;
    engine.input_unsettled = false;
}

static bool measure_hit(uint32_t index) {
    const uint32_t total = engine.frame.target_count;
    if (total == 0) {
        return false;
    }
    jui_frame_cost_reset();
    for (uint32_t step = 0; step < start_points; step++) {
        SdkPoint point = target_center(&engine.frame.targets[spread_index(step, total, index)]);
        engine.input_unsettled = false;
        if (!frame_cost_send_move(&engine, point)) {
            return false;
        }
    }
    const JuiFrameCost *cost = jui_frame_cost_state();
    samples.hit_calls[index] = cost->hit_calls;
    samples.hit_ns[index] = cost->hit_calls > 0 ? cost->hit_test_ns / cost->hit_calls : 0;
    return cost->hit_calls > 0;
}

static void focus_start(uint32_t step, uint32_t total, uint32_t index) {
    const JuiTarget *chosen = &engine.frame.targets[spread_index(step, total, index + start_points / halves)];
    restore_state();
    engine.focus.row = chosen->row;
    engine.focus.item = chosen->item;
}

static bool measure_tab(uint32_t index) {
    const uint32_t total = engine.frame.target_count;
    if (total == 0) {
        return false;
    }
    jui_frame_cost_reset();
    for (uint32_t step = 0; step < start_points; step++) {
        focus_start(step, total, index);
        if (!frame_cost_send_tab(&engine)) {
            return false;
        }
    }
    const JuiFrameCost *cost = jui_frame_cost_state();
    samples.tab_calls[index] = cost->tab_calls;
    samples.tab_ns[index] = cost->tab_calls > 0 ? cost->tab_order_ns / cost->tab_calls : 0;
    return cost->tab_calls > 0;
}

static bool frame_phase(uint32_t index, struct raster_rows *rows, FrameCostReport *report) {
    jui_frame_cost_reset();
    jui_engine_frame(&engine);
    uint64_t started = now_ns();
    bool rastered = raster_cpu(rows);
    uint64_t span = now_ns() - started;
    if (!rastered) {
        return false;
    }
    record_frame_cost(index, span);
    add_issues(report);
    return true;
}

static bool input_phase(uint32_t index, FrameCostReport *report) {
    save_state();
    bool hit = measure_hit(index);
    bool tab = hit && measure_tab(index);
    restore_state();
    samples.total_ns[index] = samples.frame_ns[index] + samples.raster_ns[index] + samples.hit_ns[index] + samples.tab_ns[index];
    add_issues(report);
    jui_engine_outbox_clear(&engine);
    return hit && tab;
}

static bool run_frame(uint32_t index, struct raster_rows *rows, FrameCostReport *report) {
    if (!frame_phase(index, rows, report)) {
        return false;
    }
    return input_phase(index, report);
}

static void fill_geometry(FrameCostReport *report) {
    report->nodes = engine.frame.nodes;
    report->draws = engine.frame.draw_count;
    report->targets = engine.frame.target_count;
    report->text_used = engine.frame.text_used;
    report->sizeof_engine = sizeof engine;
    report->sizeof_frame = sizeof engine.frame;
}

static void fill_passes(uint32_t count, FrameCostReport *report) {
    report->rebuilds_med = median_of(samples.rebuilds, count);
    report->rebuilds_max = max_of(samples.rebuilds, count);
    report->build_ns = median_of(samples.build_ns, count);
    report->constrain_ns = median_of(samples.constrain_ns, count);
    report->measure_ns = median_of(samples.measure_ns, count);
    report->paint_ns = median_of(samples.paint_ns, count);
    report->tab_ns = median_of(samples.tab_ns, count);
    report->hit_ns = median_of(samples.hit_ns, count);
    report->raster_ns = median_of(samples.raster_ns, count);
    report->frame_ns = median_of(samples.frame_ns, count);
    report->total_ns = median_of(samples.total_ns, count);
}

static void fill_calls(uint32_t count, FrameCostReport *report) {
    report->tab_calls_min = min_u32_of(samples.tab_calls, count);
    report->tab_calls_max = max_u32_of(samples.tab_calls, count);
    report->hit_calls_min = min_u32_of(samples.hit_calls, count);
    report->hit_calls_max = max_u32_of(samples.hit_calls, count);
}

static void fill_report(uint32_t count, FrameCostReport *report) {
    fill_geometry(report);
    fill_passes(count, report);
    fill_calls(count, report);
}

static bool frame_cost_sound(const FrameCostReport *report) {
    return frame_cost_counts_ok(report->refused, report->overflows) && report->coordinates == 0 && report->clock_failures == 0;
}

static bool prepare_theme(void) {
    return jui_draw_cpu_open(&drawing) && scenario_fonts_load();
}

static bool setup_engine(void) {
    jui_engine_init(&engine);
    jui_eval_regex_set(regex_package());
    jui_frame_cost_reset();
    return prepare_theme() && frame_cost_setup_surface(&engine) &&
           frame_cost_setup_viewport(&engine, viewport_width, viewport_height);
}

static bool warmup(uint32_t target_nodes, struct raster_rows *rows, FrameCostReport *report) {
    bool done = setup_engine() && frame_cost_build_tree(&engine, target_nodes);
    if (done) {
        jui_engine_frame(&engine);
        done = raster_cpu(rows);
    }
    add_issues(report);
    jui_engine_outbox_clear(&engine);
    return done;
}

bool frame_cost_run(uint32_t target_nodes, uint32_t frames, FrameCostReport *report) {
    memset(report, 0, sizeof *report);
    uint32_t count = frames == 0 ? 1 : (frames > max_frames ? max_frames : frames);
    struct raster_rows rows = {pixels, viewport_width, 0, viewport_height};
    bool done = warmup(target_nodes, &rows, report);
    for (uint32_t i = 0; done && i < count; i++) {
        done = run_frame(i, &rows, report);
    }
    fill_report(count, report);
    return done && frame_cost_sound(report);
}

bool frame_cost_run_tall(FrameCostReport *report) {
    memset(report, 0, sizeof *report);
    struct raster_rows rows = {pixels, viewport_width, 0, viewport_height};
    bool done = setup_engine() && frame_cost_build_tall_tree(&engine);
    if (done) {
        jui_engine_frame(&engine);
        done = raster_cpu(&rows);
    }
    add_issues(report);
    fill_geometry(report);
    jui_engine_outbox_clear(&engine);
    return done && frame_cost_sound(report);
}

#else

bool frame_cost_run(uint32_t target_nodes, uint32_t frames, FrameCostReport *report) {
    (void)target_nodes;
    (void)frames;
    memset(report, 0, sizeof *report);
    return false;
}

bool frame_cost_run_tall(FrameCostReport *report) {
    memset(report, 0, sizeof *report);
    return false;
}

#endif
