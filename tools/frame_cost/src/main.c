#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tools/frame_cost/src/bench.h"
#include "core/frame/frame.h"

enum {
    default_frames = 20
};

static uint32_t parse_arg(int argc, char **argv, int index, uint32_t fallback) {
    if (argc <= index) {
        return fallback;
    }
    unsigned long value = strtoul(argv[index], 0, 10);
    return value > 0 && value <= UINT32_MAX ? (uint32_t)value : fallback;
}

static void print_counts(const FrameCostReport *report) {
    printf("nodes=%u\tdraws=%u\ttargets=%u\ttext_used=%u\trefused=%u\toverflows=%u\t",
           report->nodes, report->draws, report->targets, report->text_used, report->refused, report->overflows);
    printf("coordinates=%u\tclock_failures=%u\tsizeof_engine=%zu\tsizeof_frame=%zu\t",
           report->coordinates, report->clock_failures, report->sizeof_engine, report->sizeof_frame);
    printf("rebuilds_med=%llu\trebuilds_max=%llu\t", (unsigned long long)report->rebuilds_med,
           (unsigned long long)report->rebuilds_max);
    printf("tab_calls_min=%u\ttab_calls_max=%u\thit_calls_min=%u\thit_calls_max=%u\n",
           report->tab_calls_min, report->tab_calls_max, report->hit_calls_min, report->hit_calls_max);
}

static void print_times(const FrameCostReport *report) {
    printf("build_ns=%llu\tconstrain_ns=%llu\tmeasure_ns=%llu\tpaint_ns=%llu\t",
           (unsigned long long)report->build_ns, (unsigned long long)report->constrain_ns,
           (unsigned long long)report->measure_ns, (unsigned long long)report->paint_ns);
    printf("tab_ns=%llu\thit_ns=%llu\traster_ns=%llu\tframe_ns=%llu\ttotal_ns=%llu\n",
           (unsigned long long)report->tab_ns, (unsigned long long)report->hit_ns,
           (unsigned long long)report->raster_ns, (unsigned long long)report->frame_ns,
           (unsigned long long)report->total_ns);
}

static int abort_report(const FrameCostReport *report) {
    (void)fprintf(stderr, "frame_cost: aborted nodes=%u refused=%u overflows=%u coordinates=%u clock_failures=%u\n",
                  report->nodes, report->refused, report->overflows, report->coordinates, report->clock_failures);
    return EXIT_FAILURE;
}

int main(int argc, char **argv) {
    bool tall = argc > 1 && strcmp(argv[1], "--tall") == 0;
    int offset = tall ? 2 : 1;
    uint32_t target_nodes = parse_arg(argc, argv, offset, jui_frame_node_cap);
    uint32_t frames = parse_arg(argc, argv, offset + 1, default_frames);
    FrameCostReport report;
    bool done = tall ? frame_cost_run_tall(&report) : frame_cost_run(target_nodes, frames, &report);
    if (!done) {
        return abort_report(&report);
    }
    print_counts(&report);
    print_times(&report);
    return EXIT_SUCCESS;
}
