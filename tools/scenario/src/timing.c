#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "runner.h"

enum { timing_samples = 8192, timing_path_room = 4096, nanoseconds_per_second = 1000000000, halves = 2 };

typedef struct {
    uint32_t spans[timing_samples];
    uint32_t count;
} Samples;

static Samples samples[timing_kind_count];
static uint64_t input_started;
static bool input_waiting;
static int timing_state;

static bool timing_wanted(void) {
    if (timing_state == 0) {
        timing_state = runner_frames_wanted() ? 1 : -1;
    }
    return timing_state > 0;
}

uint64_t runner_timing_now(void) {
    if (!timing_wanted()) {
        return 0;
    }
    struct timespec moment;
    (void)timespec_get(&moment, TIME_UTC);
    return (uint64_t)moment.tv_sec * nanoseconds_per_second + (uint64_t)moment.tv_nsec;
}

static uint64_t message_span;

static void timing_add(uint32_t kind, uint64_t span) {
    Samples *into = &samples[kind];
    if (timing_wanted() && into->count < timing_samples) {
        into->spans[into->count++] = span > UINT32_MAX ? UINT32_MAX : (uint32_t)span;
    }
}

void runner_timing_part(uint64_t started) {
    message_span += runner_timing_now() - started;
}

void runner_timing_message(void) {
    if (message_span != 0) {
        timing_add(timing_kind_message, message_span);
        message_span = 0;
    }
}

void runner_timing_input(void) {
    if (!input_waiting) {
        input_started = runner_timing_now();
        input_waiting = true;
    }
}

void runner_timing_framed(void) {
    if (input_waiting) {
        timing_add(timing_kind_input, runner_timing_now() - input_started);
        input_waiting = false;
    }
}

static int ascending(const void *first, const void *second) {
    uint32_t left = *(const uint32_t *)first;
    uint32_t right = *(const uint32_t *)second;
    return (left > right) - (left < right);
}

static bool write_kind(FILE *file, const char *name, Samples *kind) {
    if (kind->count == 0) {
        return true;
    }
    qsort(kind->spans, kind->count, sizeof kind->spans[0], ascending);
    uint32_t median = kind->spans[kind->count / halves];
    return fprintf(file, "%s\t%u\t%u\t%u\n", name, kind->count, median, kind->spans[kind->count - 1]) > 0;
}

bool runner_timing_write(const char *directory) {
    static char path[timing_path_room];
    if (!timing_wanted()) {
        return true;
    }
    int written = snprintf(path, sizeof path, "%s/timing.tsv", directory);
    FILE *file = written > 0 && (size_t)written < sizeof path ? fopen(path, "w") : 0;
    bool done = file != 0 && write_kind(file, "message", &samples[timing_kind_message]);
    done = done && write_kind(file, "input", &samples[timing_kind_input]);
    return file != 0 && fclose(file) == 0 && done;
}
