#include <stdio.h>
#include <time.h>

#include "core.h"
#include "loader.h"

enum {
    scene_rows = 48,
    scene_charts = 4,
    scene_bars = 24,
    warm_frames = 200,
    timed_frames = 4000
};

static uint64_t now_nanoseconds(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) {
        return 0;
    }
    return (uint64_t)time.tv_sec * 1000000000 + (uint64_t)time.tv_nsec;
}

static double frame_nanoseconds(void) {
    (void)core_frames(warm_frames);
    uint64_t start = now_nanoseconds();
    (void)core_frames(timed_frames);
    return (double)(now_nanoseconds() - start) / timed_frames;
}

static uint32_t load_both(const char *directory, uint64_t *load_nanoseconds, uint64_t *heap_bytes) {
    uint32_t status = 0;
    uint64_t start = now_nanoseconds();
    for (uint32_t slot = core_package_basic; slot <= core_package_chart; slot++) {
        LoadResult result = loader_load(directory, slot);
        status |= result.status << (8 * slot);
        *heap_bytes += result.heap_bytes;
    }
    *load_nanoseconds = now_nanoseconds() - start;
    return status;
}

int main(int count, char **arguments) {
    const char *directory = count > 1 ? arguments[1] : ".";
    core_scene(scene_rows, scene_charts, scene_bars);
    uint32_t placeholder_quads = core_frame();
    uint32_t placeholders = core_placeholders();
    double placeholder_frame = frame_nanoseconds();
    uint64_t load_nanoseconds = 0;
    uint64_t heap_bytes = 0;
    uint32_t status = load_both(directory, &load_nanoseconds, &heap_bytes);
    uint32_t quads = core_frame();
    printf("{\"status\":%u,\"placeholders\":%u,\"placeholder_quads\":%u,\"placeholder_frame_ns\":%.0f,", status,
           placeholders, placeholder_quads, placeholder_frame);
    printf("\"load_ns\":%llu,\"loader_heap_bytes\":%llu,\"quads\":%u,\"calls\":%u,\"digest\":%u,",
           (unsigned long long)load_nanoseconds, (unsigned long long)heap_bytes, quads, core_package_calls(),
           core_digest());
    printf("\"frame_ns\":%.0f}\n", frame_nanoseconds());
    return status == 0 ? 0 : 1;
}
