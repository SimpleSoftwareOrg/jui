#include "arena.h"
#include "atlas.h"
#include "driver.h"
#include <stdio.h>
#include <stdlib.h>

enum {
    arena_size = 8 * 1024 * 1024,
    font_capacity = 4 * 1024 * 1024,
    stack_probe_size = 512 * 1024,
    stack_pattern = 0xA5
};

static unsigned char arena_memory[arena_size];
static unsigned char font_data[font_capacity];
static unsigned char atlas_pixels[jui_atlas_side * jui_atlas_side];

static __attribute__((noinline)) void paint_stack(void)
{
    volatile unsigned char probe[stack_probe_size];
    int index;
    for (index = 0; index < stack_probe_size; index += 1) {
        probe[index] = stack_pattern;
    }
}

static __attribute__((noinline)) int measure_stack(void)
{
    volatile unsigned char probe[stack_probe_size];
    int untouched = 0;
    while (untouched < stack_probe_size && probe[untouched] == stack_pattern) {
        untouched += 1;
    }
    return stack_probe_size - untouched;
}

static int read_font(const char *path)
{
    FILE *file = fopen(path, "rb");
    int size;
    if (!file) {
        return -1;
    }
    size = (int)fread(font_data, 1, font_capacity, file);
    fclose(file);
    return size;
}

static int count_atlas_rows(void)
{
    int row, column;
    for (row = jui_atlas_side - 1; row >= 0; row -= 1) {
        for (column = 0; column < jui_atlas_side; column += 1) {
            if (atlas_pixels[row * jui_atlas_side + column]) {
                return row + 1;
            }
        }
    }
    return 0;
}

int main(int argument_count, char **arguments)
{
    struct jui_arena_report report;
    int font_size, pixel_height, result, stack_bytes;
    if (argument_count != 3) {
        fprintf(stderr, "usage: measure_ram font.ttf pixel_height\n");
        return 2;
    }
    font_size = read_font(arguments[1]);
    pixel_height = atoi(arguments[2]);
    if (font_size <= 0) {
        return 1;
    }
    paint_stack();
    result = jui_text_run(font_data, font_size, pixel_height, atlas_pixels, arena_memory, arena_size);
    stack_bytes = measure_stack();
    report = jui_arena_read_report();
    printf("{\"result\": %d, \"peak_live\": %zu, \"high_water\": %zu, \"allocations\": %zu, \"setup_live\": %zu, "
           "\"end_live\": %zu, \"failed\": %zu, \"stack\": %d, \"atlas_rows_used\": %d}\n",
           result, report.peak_live_bytes, report.high_water_bytes, report.allocation_count, report.setup_live_bytes,
           report.live_bytes, report.failed_allocations, stack_bytes, count_atlas_rows());
    return result < 0;
}
