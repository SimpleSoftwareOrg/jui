#include <stdio.h>
#include <stdlib.h>

#include "app.h"

enum { timing_cap = 2048 };

static uint32_t samples[timing_cap];
static uint32_t sample_count;
static uint32_t dropped;

void app_timing_note(uint64_t micros) {
    if (sample_count == timing_cap) {
        dropped++;
        return;
    }
    samples[sample_count++] = micros > UINT32_MAX ? UINT32_MAX : (uint32_t)micros;
}

static int ascending(const void *left, const void *right) {
    uint32_t first = *(const uint32_t *)left;
    uint32_t second = *(const uint32_t *)right;
    return (first > second) - (first < second);
}

bool app_timing_write(const char *path) {
    FILE *file = sample_count > 0 ? fopen(path, "w") : NULL;
    if (file == NULL) {
        return false;
    }
    qsort(samples, sample_count, sizeof samples[0], ascending);
    fprintf(file, "{\"target\": \"native_frame\", \"frames\": %u, \"dropped\": %u, \"frame_us_median\": %u, \"frame_us_max\": %u}\n", sample_count,
            dropped, samples[sample_count / 2], samples[sample_count - 1]);
    fprintf(stderr, "jui: frame time median %u us, max %u us over %u frames\n", samples[sample_count / 2], samples[sample_count - 1], sample_count);
    return fclose(file) == 0;
}
