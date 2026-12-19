#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "render/raster/raster.h"
#include "vulkan_renderer.h"

enum frames_limits {
    frames_magic = 0x4655494au,
    frames_version = 1,
    frames_batch_limit = 64,
    frames_batch_capacity = 256,
    frames_instance_limit = frames_batch_limit * frames_batch_capacity,
    frames_atlas_side = 512,
    frames_texel_bytes = 4,
    frames_pixel_limit = 4194304,
    frames_repeats = 5,
    frames_channel_tolerance = 3,
    frames_nanoseconds_per_microsecond = 1000,
    frames_microseconds_per_second = 1000000
};

struct frames_header {
    uint32_t magic;
    uint32_t version;
    uint32_t width;
    uint32_t height;
    uint32_t atlas_side;
    uint32_t texel_bytes;
    uint32_t batches;
    uint32_t frame_microseconds;
};

struct frames_batch {
    uint32_t count;
    uint32_t first;
};

static struct frames_header header;
static struct frames_batch batches[frames_batch_limit];
static struct render_instance instances[frames_instance_limit];
static uint8_t texels[frames_atlas_side * frames_atlas_side * frames_texel_bytes];
static uint8_t expected[(size_t)frames_pixel_limit * raster_pixel_bytes];

static bool read_batches(FILE *file) {
    uint32_t filled = 0;
    bool done = header.batches <= frames_batch_limit;
    for (uint32_t batch = 0; batch < header.batches && done; batch++) {
        done = fread(&batches[batch], sizeof batches[batch], 1, file) == 1;
        done = done && batches[batch].first == filled && batches[batch].count <= frames_instance_limit - filled;
        done = done && fread(instances + filled, sizeof *instances, batches[batch].count, file) == batches[batch].count;
        filled += done ? batches[batch].count : 0;
    }
    return done;
}

static bool read_frame(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    bool done = fread(&header, sizeof header, 1, file) == 1 && header.magic == frames_magic && header.version == frames_version;
    done = done && header.atlas_side == frames_atlas_side && header.texel_bytes == frames_texel_bytes;
    done = done && header.width > 0 && (uint64_t)header.width * header.height <= frames_pixel_limit && read_batches(file);
    done = done && fread(texels, 1, sizeof texels, file) == sizeof texels;
    size_t pixels = (size_t)header.width * header.height * raster_pixel_bytes;
    done = done && fread(expected, 1, pixels, file) == pixels;
    return fclose(file) == 0 && done;
}

static uint64_t clock_microseconds(void) {
    struct timespec moment;
    (void)timespec_get(&moment, TIME_UTC);
    return (uint64_t)moment.tv_sec * frames_microseconds_per_second + (uint64_t)moment.tv_nsec / frames_nanoseconds_per_microsecond;
}

static bool draw_batches(void) {
    struct render_surface surface = {header.width, header.height, frames_atlas_side, frames_atlas_side};
    bool drawn = true;
    for (uint32_t batch = 0; batch < header.batches && drawn; batch++) {
        struct render_list list;
        render_list_reset(&list, instances + batches[batch].first, batches[batch].count, &surface);
        list.count = batches[batch].count;
        list.first = batches[batch].first;
        drawn = batch + 1 < header.batches ? vulkan_renderer_part(&list) : vulkan_renderer_draw(&list);
    }
    return drawn;
}

static uint32_t median(uint32_t *spans) {
    for (uint32_t index = 1; index < frames_repeats; index++) {
        for (uint32_t place = index; place > 0 && spans[place - 1] > spans[place]; place--) {
            uint32_t held = spans[place];
            spans[place] = spans[place - 1];
            spans[place - 1] = held;
        }
    }
    return spans[frames_repeats / 2];
}

static bool draw_timed(uint32_t *span) {
    uint32_t spans[frames_repeats];
    bool drawn = header.batches > 0;
    for (uint32_t run = 0; run < frames_repeats && drawn; run++) {
        uint64_t start = clock_microseconds();
        drawn = draw_batches();
        spans[run] = (uint32_t)(clock_microseconds() - start);
    }
    *span = drawn ? median(spans) : 0;
    return drawn;
}

static uint32_t largest_difference(const uint8_t *actual) {
    uint32_t largest = 0;
    size_t bytes = (size_t)header.width * header.height * raster_pixel_bytes;
    for (size_t place = 0; place < bytes; place++) {
        int delta = abs((int)actual[place] - (int)expected[place]);
        largest = (uint32_t)delta > largest ? (uint32_t)delta : largest;
    }
    return largest;
}

static bool start_renderer(void) {
    struct vulkan_renderer_config config = {header.width, header.height, frames_instance_limit, frames_atlas_side, getenv("JUI_NO_VALIDATION") == NULL, false};
    struct render_atlas atlas = {texels, frames_atlas_side, frames_atlas_side};
    struct render_area whole = {0, 0, frames_atlas_side, frames_atlas_side};
    return vulkan_renderer_start(&config) && vulkan_renderer_atlas(&atlas, &whole);
}

static uint32_t instance_total(void) {
    return header.batches == 0 ? 0 : batches[header.batches - 1].first + batches[header.batches - 1].count;
}

static bool bench_frame(const char *path, struct vulkan_renderer_report *total) {
    uint32_t span = 0;
    bool drawn = read_frame(path) && start_renderer() && draw_timed(&span);
    uint32_t largest = drawn ? largest_difference(vulkan_renderer_pixels()) : 255;
    vulkan_renderer_stop();
    struct vulkan_renderer_report report = vulkan_renderer_report();
    printf("%s\t%u\t%u\t%u\t%u\t%u\t%u\n", path, header.batches, instance_total(), header.frame_microseconds, span, largest, report.validation_messages);
    total->validation_messages += report.validation_messages;
    total->faults += report.faults;
    snprintf(total->device_name, sizeof total->device_name, "%s", report.device_name);
    return drawn && largest <= frames_channel_tolerance;
}

int main(int count, char **arguments) {
    struct vulkan_renderer_report total;
    memset(&total, 0, sizeof total);
    bool passed = count > 1;
    for (int argument = 1; argument < count; argument++) {
        passed = bench_frame(arguments[argument], &total) && passed;
    }
    fprintf(stderr, "frames: device %s, validation messages %u, faults %u\n", total.device_name, total.validation_messages, total.faults);
    passed = passed && total.validation_messages == 0 && total.faults == 0;
    fprintf(stderr, "frames: %s\n", passed ? "PASS" : "FAIL");
    return passed ? 0 : 1;
}
