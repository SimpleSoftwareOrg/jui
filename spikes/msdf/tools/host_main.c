#define _POSIX_C_SOURCE 199309L
#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { glyph_limit = 4096, repeat_count = 7 };

static int glyph_list[glyph_limit];
static double glyph_best[glyph_limit];

static double now_seconds(void)
{
    struct timespec moment;
    clock_gettime(CLOCK_MONOTONIC, &moment);
    return (double)moment.tv_sec + (double)moment.tv_nsec * 0.000000001;
}

static int load_font(const char *path)
{
    FILE *file = fopen(path, "rb");
    size_t size;
    if (!file) {
        return -1;
    }
    size = fread(jui_font_buffer(), 1, (size_t)jui_font_capacity(), file);
    fclose(file);
    return size > 0 && size < (size_t)jui_font_capacity() ? jui_font_open() : -1;
}

static int load_glyphs(const char *path)
{
    FILE *file = fopen(path, "r");
    int count = 0;
    if (!file) {
        return -1;
    }
    while (count < glyph_limit && fscanf(file, "%d", &glyph_list[count]) == 1) {
        count += 1;
    }
    fclose(file);
    return count;
}

static int dump_glyphs(int count, const char *path)
{
    FILE *file = fopen(path, "wb");
    const struct msdf_glyph_box *box = jui_glyph_box();
    int i, result, header[5], failures = 0, segments = 0, texels = 0, arena = 0;
    if (!file) {
        return -1;
    }
    for (i = 0; i < count; i += 1) {
        result = jui_glyph_render(glyph_list[i]);
        failures += result < 0;
        header[0] = glyph_list[i];
        header[1] = result > 0 ? box->width : 0;
        header[2] = result > 0 ? box->height : 0;
        header[3] = box->advance;
        header[4] = result;
        fwrite(header, sizeof header, 1, file);
        fwrite(&box->plane_left, sizeof(double), 4, file);
        fwrite(jui_tile_pixels(), 3, (size_t)(header[1] * header[2]), file);
        segments = jui_glyph_segments() > segments && result > 0 ? jui_glyph_segments() : segments;
        texels = header[1] * header[2] > texels ? header[1] * header[2] : texels;
        arena = jui_arena_peak() > arena ? jui_arena_peak() : arena;
    }
    fclose(file);
    printf("{\"kind\": \"dump\", \"glyphs\": %d, \"failures\": %d, \"max_segments\": %d, \"max_texels\": %d, "
           "\"arena_peak\": %d, \"scratch_bytes\": %d, \"shape_bytes\": %d, \"tile_bytes\": %d, "
           "\"arena_bytes\": %d, \"font_info_bytes\": %d, \"outline_bytes\": %d, \"pixel_bytes\": %d}\n",
           count, failures, segments, texels, arena, jui_scratch_bytes(), (int)sizeof(struct msdf_shape),
           (int)sizeof(struct msdf_tile), (int)sizeof(struct msdf_arena), (int)sizeof(stbtt_fontinfo),
           (int)(sizeof(struct msdf_raw_outline) + sizeof(struct msdf_explicit_point) * MSDF_SEGMENT_CAPACITY),
           MSDF_TEXEL_CAPACITY * 3);
    return 0;
}

static int compare_doubles(const void *first, const void *second)
{
    double left = *(const double *)first, right = *(const double *)second;
    return left < right ? -1 : left > right;
}

static void time_glyphs(int count, const char *label)
{
    double first_pass = 0.0, best_pass = 1000000000.0, pass, start, elapsed, total = 0.0;
    int repeat, i;
    for (i = 0; i < count; i += 1) {
        glyph_best[i] = 1000000000.0;
    }
    for (repeat = 0; repeat < repeat_count; repeat += 1) {
        pass = 0.0;
        for (i = 0; i < count; i += 1) {
            start = now_seconds();
            jui_glyph_render(glyph_list[i]);
            elapsed = now_seconds() - start;
            pass += elapsed;
            glyph_best[i] = elapsed < glyph_best[i] ? elapsed : glyph_best[i];
        }
        first_pass = repeat == 0 ? pass : first_pass;
        best_pass = pass < best_pass ? pass : best_pass;
    }
    for (i = 0; i < count; i += 1) {
        total += glyph_best[i];
    }
    qsort(glyph_best, (size_t)count, sizeof glyph_best[0], compare_doubles);
    printf("{\"kind\": \"time\", \"set\": \"%s\", \"glyphs\": %d, \"first_pass_ms\": %.3f, \"best_pass_ms\": %.3f, "
           "\"mean_us\": %.2f, \"median_us\": %.2f, \"max_us\": %.2f}\n", label, count, first_pass * 1000.0,
           best_pass * 1000.0, total / count * 1000000.0, glyph_best[count / 2] * 1000000.0, glyph_best[count - 1] * 1000000.0);
}

int main(int argument_count, char **arguments)
{
    int count;
    if (argument_count != 5 || load_font(arguments[1]) || (count = load_glyphs(arguments[2])) <= 0) {
        fprintf(stderr, "usage: host font.ttf glyphs.txt dump|time output-or-label\n");
        return 2;
    }
    if (!strcmp(arguments[3], "dump")) {
        return dump_glyphs(count, arguments[4]) ? 1 : 0;
    }
    time_glyphs(count, arguments[4]);
    return 0;
}
