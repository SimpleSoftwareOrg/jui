#ifndef JUI_TOOLS_FRAME_COST_BENCH_H
#define JUI_TOOLS_FRAME_COST_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t nodes;
    uint32_t draws;
    uint32_t targets;
    uint32_t text_used;
    uint32_t refused;
    uint32_t overflows;
    uint32_t coordinates;
    uint32_t clock_failures;
    uint64_t rebuilds_med;
    uint64_t rebuilds_max;
    uint32_t tab_calls_min;
    uint32_t tab_calls_max;
    uint32_t hit_calls_min;
    uint32_t hit_calls_max;
    uint64_t build_ns;
    uint64_t constrain_ns;
    uint64_t measure_ns;
    uint64_t paint_ns;
    uint64_t tab_ns;
    uint64_t hit_ns;
    uint64_t raster_ns;
    uint64_t frame_ns;
    uint64_t total_ns;
    size_t sizeof_engine;
    size_t sizeof_frame;
} FrameCostReport;

bool frame_cost_counts_ok(uint32_t refused, uint32_t overflows);
bool frame_cost_run(uint32_t target_nodes, uint32_t frames, FrameCostReport *report);
bool frame_cost_run_tall(FrameCostReport *report);

#endif
