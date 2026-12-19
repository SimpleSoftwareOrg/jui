#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "render/raster/raster.h"
#include "render/scenes/scenes.h"
#include "vulkan_renderer.h"

enum golden_limits { golden_channel_tolerance = 2, golden_pixel_limit = 512 * 512, golden_pixel_bytes = 4 };

struct golden_difference {
    uint32_t pixels;
    uint32_t largest;
};

static struct render_instance storage[scenes_instance_capacity];
static uint8_t expected[golden_pixel_limit * golden_pixel_bytes];

static struct golden_difference compare(const uint8_t *actual, size_t count) {
    struct golden_difference difference = {0, 0};
    for (size_t pixel = 0; pixel < count; pixel++) {
        uint32_t largest = 0;
        for (size_t channel = 0; channel < golden_pixel_bytes; channel++) {
            int delta = abs((int)actual[pixel * golden_pixel_bytes + channel] - (int)expected[pixel * golden_pixel_bytes + channel]);
            largest = (uint32_t)delta > largest ? (uint32_t)delta : largest;
        }
        difference.pixels += largest > 0 ? 1u : 0u;
        difference.largest = largest > difference.largest ? largest : difference.largest;
    }
    return difference;
}

static void write_image(const char *directory, const char *title, const uint8_t *pixels, struct render_surface surface) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.ppm", directory, title);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return;
    }
    fprintf(file, "P6 %u %u 255\n", surface.width, surface.height);
    for (size_t pixel = 0; pixel < (size_t)surface.width * surface.height; pixel++) {
        fwrite(pixels + pixel * golden_pixel_bytes, 1, 3, file);
    }
    fclose(file);
}

#ifdef JUI_VULKAN_SC
static const bool renderer_grows = false;
#else
static const bool renderer_grows = true;
#endif

static bool start_resized(struct render_surface surface, uint32_t shrink) {
    uint32_t start = renderer_grows ? shrink : 1;
    struct vulkan_renderer_config config = {surface.width / start, surface.height / start, scenes_instance_capacity, scenes_atlas_size,
                                            getenv("JUI_NO_VALIDATION") == NULL, false};
    struct render_area whole = {0, 0, scenes_atlas_size, scenes_atlas_size};
    return vulkan_renderer_start(&config) && vulkan_renderer_atlas(scenes_atlas(), &whole) &&
           vulkan_renderer_resize(surface.width / shrink, surface.height / shrink) && vulkan_renderer_resize(surface.width, surface.height);
}

static bool draw_in_parts(const struct render_list *list) {
    uint32_t half = list->count / 2u;
    struct render_list front = *list;
    struct render_list back = *list;
    front.count = half;
    back.items = list->items + half;
    back.first = half;
    back.count = list->count - half;
    return vulkan_renderer_part(&front) && vulkan_renderer_draw(&back);
}

static bool draw_scene(uint32_t name, const char *directory, struct vulkan_renderer_report *total) {
    struct render_surface surface = scenes_surface(name);
    struct render_list list;
    render_list_reset(&list, storage, scenes_instance_capacity, &surface);
    struct raster_rows rows = {expected, surface.width, 0, surface.height};
    bool drawn = scenes_build(name, &list) && start_resized(surface, name % 2 + 1) && vulkan_renderer_draw(&list);
    raster_rows(&list, scenes_atlas(), &rows);
    struct golden_difference difference = drawn ? compare(vulkan_renderer_pixels(), (size_t)surface.width * surface.height) : (struct golden_difference){0, 255};
    if (drawn && directory != NULL) {
        write_image(directory, scenes_title(name), vulkan_renderer_pixels(), surface);
    }
    bool parted = drawn && draw_in_parts(&list);
    struct golden_difference halves = parted ? compare(vulkan_renderer_pixels(), (size_t)surface.width * surface.height) : (struct golden_difference){0, 255};
    vulkan_renderer_stop();
    struct vulkan_renderer_report report = vulkan_renderer_report();
    printf("%-16s %4ux%-4u instances %3u list %016llx differing pixels %5u largest %3u in two parts %3u validation %u faults %u\n", scenes_title(name),
           surface.width, surface.height, list.count, (unsigned long long)render_list_digest(&list), difference.pixels, difference.largest, halves.largest,
           report.validation_messages, report.faults);
    total->validation_messages += report.validation_messages;
    total->faults += report.faults;
    snprintf(total->device_name, sizeof total->device_name, "%s", report.device_name);
    return drawn && difference.largest <= golden_channel_tolerance && halves.largest <= golden_channel_tolerance;
}

int main(int argc, char **argv) {
    const char *directory = argc > 1 ? argv[1] : NULL;
    struct vulkan_renderer_report total;
    memset(&total, 0, sizeof total);
    bool passed = true;
    for (uint32_t name = 0; name < scenes_count; name++) {
        passed = draw_scene(name, directory, &total) && passed;
    }
    printf("device %s, validation messages %u, faults %u\n", total.device_name, total.validation_messages, total.faults);
    passed = passed && total.validation_messages == 0 && total.faults == 0;
    printf("%s\n", passed ? "PASS" : "FAIL");
    return passed ? 0 : 1;
}
