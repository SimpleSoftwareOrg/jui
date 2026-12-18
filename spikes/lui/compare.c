#define _POSIX_C_SOURCE 199309L
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
    font_capacity = 4 * 1024 * 1024,
    glyph_limit = 65536,
    variant_limit = 4,
    label_width = 250,
    line_gap = 8,
    label_pixels = 13,
    line_capacity = 2400,
    zoom_factor = 4,
    zoom_offset = 118,
    zoom_width = 170,
    scratch_side = 160
};

struct msdf_glyph {
    int present;
    int atlas_x, atlas_y, atlas_width, atlas_height;
    float plane_left, plane_bottom, plane_right, plane_top;
};

struct msdf_atlas {
    char label[64];
    int width, height;
    float glyph_pixels, pixel_range;
    unsigned char *texels;
    struct msdf_glyph *glyphs;
};

struct ink {
    unsigned char *pixels;
    int width, height;
};

struct line_metrics {
    long inked, solid, ink_sum, absolute_sum;
    int maximum;
};

static const char quality_text[] = "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω";
static const int ui_sizes[] = { 12, 14, 16, 24 };
static unsigned char font_data[font_capacity];
static stbtt_fontinfo font;
static struct msdf_atlas variants[variant_limit];
static int variant_count;
static int glyph_set[glyph_limit];
static int glyph_set_count;

static int decode_utf8(const char *text, int offset, unsigned *codepoint)
{
    unsigned char lead = (unsigned char)text[offset];
    int count = lead < 0x80u ? 1 : lead < 0xE0u ? 2 : lead < 0xF0u ? 3 : 4;
    unsigned value = count == 1 ? lead : (unsigned)(lead & (0xFFu >> (count + 1)));
    int index;
    for (index = 1; index < count; index += 1) {
        value = (value << 6) | ((unsigned char)text[offset + index] & 0x3Fu);
    }
    *codepoint = value;
    return count;
}

static void add_ink(struct ink *ink, int column, int row, int coverage)
{
    int total;
    if (column < 0 || row < 0 || column >= ink->width || row >= ink->height) {
        return;
    }
    total = ink->pixels[row * ink->width + column] + coverage;
    ink->pixels[row * ink->width + column] = (unsigned char)(total > 255 ? 255 : total);
}

static void stamp_stb_glyph(struct ink *ink, int glyph, float scale, int origin_x, int baseline)
{
    static unsigned char glyph_pixels[scratch_side * scratch_side];
    int left_edge, top_edge, right_edge, bottom_edge, row, column;
    stbtt_GetGlyphBitmapBox(&font, glyph, scale, scale, &left_edge, &top_edge, &right_edge, &bottom_edge);
    if (right_edge <= left_edge || bottom_edge <= top_edge || right_edge - left_edge > scratch_side ||
        bottom_edge - top_edge > scratch_side) {
        return;
    }
    stbtt_MakeGlyphBitmap(&font, glyph_pixels, right_edge - left_edge, bottom_edge - top_edge, scratch_side, scale,
                          scale, glyph);
    for (row = 0; row < bottom_edge - top_edge; row += 1) {
        for (column = 0; column < right_edge - left_edge; column += 1) {
            add_ink(ink, origin_x + left_edge + column, baseline + top_edge + row,
                    glyph_pixels[row * scratch_side + column]);
        }
    }
}

static float median_of_three(float first, float second, float third)
{
    return fmaxf(fminf(first, second), fminf(fmaxf(first, second), third));
}

static float texel(const struct msdf_atlas *atlas, int column, int row, int channel)
{
    column = column < 0 ? 0 : column >= atlas->width ? atlas->width - 1 : column;
    row = row < 0 ? 0 : row >= atlas->height ? atlas->height - 1 : row;
    return (float)atlas->texels[(row * atlas->width + column) * 3 + channel] / 255.0f;
}

static float bilinear_distance(const struct msdf_atlas *atlas, float atlas_x, float atlas_y)
{
    float shifted_x = atlas_x - 0.5f, shifted_y = atlas_y - 0.5f;
    int left = (int)floorf(shifted_x), top = (int)floorf(shifted_y), channel;
    float weight_x = shifted_x - (float)left, weight_y = shifted_y - (float)top, mixed[3];
    for (channel = 0; channel < 3; channel += 1) {
        float upper = texel(atlas, left, top, channel) +
                      (texel(atlas, left + 1, top, channel) - texel(atlas, left, top, channel)) * weight_x;
        float lower = texel(atlas, left, top + 1, channel) +
                      (texel(atlas, left + 1, top + 1, channel) - texel(atlas, left, top + 1, channel)) * weight_x;
        mixed[channel] = upper + (lower - upper) * weight_y;
    }
    return median_of_three(mixed[0], mixed[1], mixed[2]);
}

static void stamp_msdf_glyph(struct ink *ink, const struct msdf_atlas *atlas, int glyph, float size, int origin_x,
                             int baseline)
{
    const struct msdf_glyph *entry = &atlas->glyphs[glyph];
    float left, right, top, bottom, screen_range, local_x, local_y, coverage;
    int column, row;
    if (!entry->present) {
        return;
    }
    left = (float)origin_x + entry->plane_left * size;
    right = (float)origin_x + entry->plane_right * size;
    top = (float)baseline - entry->plane_top * size;
    bottom = (float)baseline - entry->plane_bottom * size;
    screen_range = atlas->pixel_range * size / atlas->glyph_pixels;
    for (row = (int)floorf(top); row < (int)ceilf(bottom); row += 1) {
        for (column = (int)floorf(left); column < (int)ceilf(right); column += 1) {
            local_x = ((float)column + 0.5f - left) / (right - left);
            local_y = ((float)row + 0.5f - top) / (bottom - top);
            if (local_x < 0.0f || local_x > 1.0f || local_y < 0.0f || local_y > 1.0f) {
                continue;
            }
            coverage = (bilinear_distance(atlas, (float)entry->atlas_x + local_x * (float)entry->atlas_width,
                                          (float)entry->atlas_y + local_y * (float)entry->atlas_height) -
                        0.5f) * screen_range + 0.5f;
            coverage = coverage < 0.0f ? 0.0f : coverage > 1.0f ? 1.0f : coverage;
            add_ink(ink, column, row, (int)(coverage * 255.0f + 0.5f));
        }
    }
}

static void draw_text(struct ink *ink, const struct msdf_atlas *atlas, const char *text, int pixel_size, int left,
                      int baseline)
{
    float scale = stbtt_ScaleForMappingEmToPixels(&font, (float)pixel_size);
    float pen = (float)left;
    int previous = 0, offset = 0, advance, bearing, glyph;
    unsigned codepoint;
    while (text[offset]) {
        offset += decode_utf8(text, offset, &codepoint);
        glyph = stbtt_FindGlyphIndex(&font, (int)codepoint);
        if (previous) {
            pen += scale * (float)stbtt_GetGlyphKernAdvance(&font, previous, glyph);
        }
        if (atlas) {
            stamp_msdf_glyph(ink, atlas, glyph, (float)pixel_size, (int)(pen + 0.5f), baseline);
        } else {
            stamp_stb_glyph(ink, glyph, scale, (int)(pen + 0.5f), baseline);
        }
        stbtt_GetGlyphHMetrics(&font, glyph, &advance, &bearing);
        pen += scale * (float)advance;
        previous = glyph;
    }
}

static void measure_line(struct line_metrics *metrics, const struct ink *reference, const struct ink *candidate)
{
    int index, delta;
    memset(metrics, 0, sizeof *metrics);
    for (index = 0; index < reference->width * reference->height; index += 1) {
        if (!reference->pixels[index] && !candidate->pixels[index]) {
            continue;
        }
        delta = abs((int)reference->pixels[index] - (int)candidate->pixels[index]);
        metrics->inked += 1;
        metrics->absolute_sum += delta;
        metrics->ink_sum += candidate->pixels[index];
        metrics->solid += candidate->pixels[index] > 204;
        if (delta > metrics->maximum) {
            metrics->maximum = delta;
        }
    }
}

static long ink_total(const struct ink *ink)
{
    long total = 0;
    int index;
    for (index = 0; index < ink->width * ink->height; index += 1) {
        total += ink->pixels[index];
    }
    return total;
}

static void blit_ink(struct ink *image, const struct ink *line, int top, int width)
{
    int row, column, value;
    for (row = 0; row < line->height && top + row < image->height; row += 1) {
        for (column = 0; column < width && column < line->width; column += 1) {
            value = image->pixels[(top + row) * image->width + label_width + column] - line->pixels[row * line->width +
                                                                                                    column];
            image->pixels[(top + row) * image->width + label_width + column] = (unsigned char)(value < 0 ? 0 : value);
        }
    }
}

static void draw_label(struct ink *image, const char *text, int baseline)
{
    static unsigned char label_pixels_buffer[label_width * 40];
    struct ink label = { label_pixels_buffer, label_width, 40 };
    int row, column, value;
    memset(label_pixels_buffer, 0, sizeof label_pixels_buffer);
    draw_text(&label, NULL, text, label_pixels, 4, 24);
    for (row = 0; row < 40; row += 1) {
        for (column = 0; column < label_width; column += 1) {
            int target_row = baseline - 24 + row;
            if (target_row < 0 || target_row >= image->height) {
                continue;
            }
            value = image->pixels[target_row * image->width + column] - label_pixels_buffer[row * label_width + column];
            image->pixels[target_row * image->width + column] = (unsigned char)(value < 0 ? 0 : value);
        }
    }
}

static int write_pgm(const char *path, const struct ink *image)
{
    FILE *file = fopen(path, "wb");
    if (!file) {
        return -1;
    }
    fprintf(file, "P5\n%d %d\n255\n", image->width, image->height);
    fwrite(image->pixels, 1, (size_t)(image->width * image->height), file);
    fclose(file);
    return 0;
}

static const char *method_name(int method)
{
    return method == 0 ? "stb coverage" : variants[method - 1].label;
}

static int line_height_for(int pixel_size)
{
    return pixel_size * 4 / 3 + 6;
}

static void copy_band(struct ink *band, const struct ink *line, int band_top)
{
    int row;
    for (row = 0; row < band->height; row += 1) {
        memcpy(band->pixels + row * band->width, line->pixels + (band_top + row) * line->width, (size_t)band->width);
    }
}

static void zoom_band(struct ink *zoom, const struct ink *band, int zoom_top)
{
    int row, column;
    for (row = 0; row < band->height * zoom_factor; row += 1) {
        for (column = 0; column < zoom->width; column += 1) {
            zoom->pixels[(zoom_top + row) * zoom->width + column] =
                (unsigned char)(255 - band->pixels[(row / zoom_factor) * band->width + zoom_offset +
                                                   column / zoom_factor]);
        }
    }
}

static void print_quality(int scale_factor, int size_index, int method, const struct ink *reference,
                          const struct ink *candidate)
{
    struct line_metrics metrics;
    measure_line(&metrics, reference, candidate);
    printf("{\"kind\": \"quality\", \"scale\": %d, \"css_px\": %d, \"device_px\": %d, \"method\": \"%s\", "
           "\"inked_pixels\": %ld, \"mean_difference_vs_stb\": %.2f, \"maximum_difference_vs_stb\": %d, "
           "\"ink_ratio_vs_stb\": %.4f, \"solid_share\": %.3f}\n",
           scale_factor, ui_sizes[size_index], ui_sizes[size_index] * scale_factor, method_name(method),
           metrics.inked, (double)metrics.absolute_sum / (double)(metrics.inked ? metrics.inked : 1),
           metrics.maximum, (double)ink_total(candidate) / (double)ink_total(reference),
           (double)metrics.solid / (double)(metrics.inked ? metrics.inked : 1));
}

static void render_sheet(const char *path, const char *zoom_path, int scale_factor, int canvas_width)
{
    static unsigned char reference_pixels[line_capacity * 160], candidate_pixels[line_capacity * 160];
    static unsigned char band_pixels[line_capacity * 160];
    int method_count = variant_count + 1, size_index, method, top = line_gap / 2, zoom_top = 0;
    struct ink image, zoom;
    char label[96];
    image.width = label_width + canvas_width;
    image.height = line_gap;
    for (size_index = 0; size_index < 4; size_index += 1) {
        image.height += line_height_for(ui_sizes[size_index] * scale_factor) * method_count;
    }
    image.pixels = malloc((size_t)(image.width * image.height));
    memset(image.pixels, 255, (size_t)(image.width * image.height));
    zoom.width = zoom_width * zoom_factor;
    zoom.height = line_height_for(ui_sizes[0] * scale_factor) * method_count * zoom_factor;
    zoom.pixels = malloc((size_t)(zoom.width * zoom.height));
    memset(zoom.pixels, 255, (size_t)(zoom.width * zoom.height));
    for (size_index = 0; size_index < 4; size_index += 1) {
        int pixel_size = ui_sizes[size_index] * scale_factor, baseline = pixel_size + 6;
        struct ink reference = { reference_pixels, line_capacity, pixel_size * 2 + 12 };
        struct ink candidate = { candidate_pixels, line_capacity, pixel_size * 2 + 12 };
        struct ink band = { band_pixels, line_capacity, line_height_for(pixel_size) };
        memset(reference_pixels, 0, sizeof reference_pixels);
        draw_text(&reference, NULL, quality_text, pixel_size, 0, baseline);
        for (method = 0; method < method_count; method += 1) {
            memset(candidate_pixels, 0, sizeof candidate_pixels);
            draw_text(&candidate, method ? &variants[method - 1] : NULL, quality_text, pixel_size, 0, baseline);
            print_quality(scale_factor, size_index, method, &reference, &candidate);
            copy_band(&band, &candidate, baseline - pixel_size - 3);
            blit_ink(&image, &band, top, canvas_width);
            if (size_index == 0) {
                zoom_band(&zoom, &band, zoom_top);
                zoom_top += band.height * zoom_factor;
            }
            if (scale_factor == 1) {
                snprintf(label, sizeof label, "%s, %d px", method_name(method), pixel_size);
            } else {
                snprintf(label, sizeof label, "%s, %d px @%dx", method_name(method), ui_sizes[size_index],
                         scale_factor);
            }
            draw_label(&image, label, top + pixel_size + 3);
            top += band.height;
        }
    }
    write_pgm(path, &image);
    write_pgm(zoom_path, &zoom);
    free(image.pixels);
    free(zoom.pixels);
}

static int compare_heights(const void *first, const void *second)
{
    const int *left = first, *right = second;
    return right[1] != left[1] ? right[1] - left[1] : right[0] - left[0];
}

static void pack_coverage_atlas(const char *set_name, const int *glyphs, int count, int pixel_size)
{
    static int boxes[glyph_limit][2];
    float scale = stbtt_ScaleForMappingEmToPixels(&font, (float)pixel_size);
    int index, packed = 0, best_width = 0, best_height = 0, width;
    long area = 0;
    for (index = 0; index < count; index += 1) {
        int left_edge, top_edge, right_edge, bottom_edge;
        stbtt_GetGlyphBitmapBox(&font, glyphs[index], scale, scale, &left_edge, &top_edge, &right_edge, &bottom_edge);
        if (right_edge > left_edge && bottom_edge > top_edge) {
            boxes[packed][0] = right_edge - left_edge;
            boxes[packed][1] = bottom_edge - top_edge;
            area += (long)boxes[packed][0] * boxes[packed][1];
            packed += 1;
        }
    }
    qsort(boxes, (size_t)packed, sizeof boxes[0], compare_heights);
    for (width = 64; width <= 4096; width *= 2) {
        int cursor_x = 1, cursor_y = 1, shelf = 0, height = 1;
        for (index = 0; index < packed; index += 1) {
            if (cursor_x + boxes[index][0] + 1 > width) {
                cursor_y += shelf + 1;
                cursor_x = 1;
                shelf = 0;
            }
            cursor_x += boxes[index][0] + 1;
            shelf = boxes[index][1] > shelf ? boxes[index][1] : shelf;
        }
        while (height < cursor_y + shelf + 1) {
            height *= 2;
        }
        if (height <= width * 2 && (!best_width || (long)width * height < (long)best_width * best_height)) {
            best_width = width;
            best_height = height;
        }
    }
    printf("{\"kind\": \"coverage_atlas\", \"set\": \"%s\", \"device_px\": %d, \"glyphs\": %d, \"inked_glyphs\": %d, "
           "\"glyph_area\": %ld, \"atlas_width\": %d, \"atlas_height\": %d}\n",
           set_name, pixel_size, count, packed, area, best_width, best_height);
}

static void collect_glyph_set(void)
{
    static unsigned char seen[glyph_limit];
    int codepoint, glyph;
    for (codepoint = 0; codepoint < 0x10000; codepoint += 1) {
        glyph = stbtt_FindGlyphIndex(&font, codepoint);
        if (glyph && !seen[glyph]) {
            seen[glyph] = 1;
            glyph_set[glyph_set_count++] = glyph;
        }
    }
}

static void count_kerning_pairs(void)
{
    long pairs = 0;
    int first, second;
    for (first = 0; first < glyph_set_count; first += 1) {
        for (second = 0; second < glyph_set_count; second += 1) {
            pairs += stbtt_GetGlyphKernAdvance(&font, glyph_set[first], glyph_set[second]) != 0;
        }
    }
    printf("{\"kind\": \"kerning\", \"mapped_glyphs\": %d, \"nonzero_pairs\": %ld}\n", glyph_set_count, pairs);
}

static void report_coverage_atlases(void)
{
    static const int sizes[] = { 12, 14, 16, 20, 24, 28, 32, 40, 48 };
    static int sample_glyphs[256];
    static unsigned char seen[glyph_limit];
    int sample_count = 0, offset = 0, index, glyph;
    unsigned codepoint;
    while (quality_text[offset]) {
        offset += decode_utf8(quality_text, offset, &codepoint);
        glyph = stbtt_FindGlyphIndex(&font, (int)codepoint);
        if (!seen[glyph]) {
            seen[glyph] = 1;
            sample_glyphs[sample_count++] = glyph;
        }
    }
    for (index = 0; index < (int)(sizeof sizes / sizeof sizes[0]); index += 1) {
        pack_coverage_atlas("all", glyph_set, glyph_set_count, sizes[index]);
        pack_coverage_atlas("sample", sample_glyphs, sample_count, sizes[index]);
    }
}

static double seconds_now(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec * 1e-9;
}

static void time_rasterisation(void)
{
    static const int sizes[] = { 12, 16, 24, 48 };
    static unsigned char glyph_pixels[scratch_side * scratch_side];
    int size_index, index, repeat;
    for (size_index = 0; size_index < 4; size_index += 1) {
        float scale = stbtt_ScaleForMappingEmToPixels(&font, (float)sizes[size_index]);
        double start = seconds_now(), elapsed;
        for (repeat = 0; repeat < 5; repeat += 1) {
            for (index = 0; index < glyph_set_count; index += 1) {
                int left_edge, top_edge, right_edge, bottom_edge;
                stbtt_GetGlyphBitmapBox(&font, glyph_set[index], scale, scale, &left_edge, &top_edge, &right_edge,
                                        &bottom_edge);
                if (right_edge > left_edge && bottom_edge > top_edge && right_edge - left_edge <= scratch_side &&
                    bottom_edge - top_edge <= scratch_side) {
                    stbtt_MakeGlyphBitmap(&font, glyph_pixels, right_edge - left_edge, bottom_edge - top_edge,
                                          scratch_side, scale, scale, glyph_set[index]);
                }
            }
        }
        elapsed = (seconds_now() - start) / 5.0;
        printf("{\"kind\": \"raster_time\", \"device_px\": %d, \"glyphs\": %d, \"milliseconds\": %.2f, "
               "\"microseconds_per_glyph\": %.2f}\n", sizes[size_index], glyph_set_count, elapsed * 1e3,
               elapsed * 1e6 / glyph_set_count);
    }
}

static int load_variant(const char *directory)
{
    struct msdf_atlas *atlas = &variants[variant_count];
    char path[1024];
    FILE *file;
    int glyph, atlas_x, atlas_y, width, height;
    float left, bottom, right, top;
    size_t texel_bytes;
    snprintf(path, sizeof path, "%s/glyphs.txt", directory);
    file = fopen(path, "r");
    if (!file || fscanf(file, "%63s %d %d %f %f", atlas->label, &atlas->width, &atlas->height, &atlas->glyph_pixels,
                        &atlas->pixel_range) != 5) {
        return -1;
    }
    for (atlas_x = 0; atlas->label[atlas_x]; atlas_x += 1) {
        atlas->label[atlas_x] = atlas->label[atlas_x] == '_' ? ' ' : atlas->label[atlas_x];
    }
    atlas->glyphs = calloc(glyph_limit, sizeof *atlas->glyphs);
    while (fscanf(file, "%d %d %d %d %d %f %f %f %f", &glyph, &atlas_x, &atlas_y, &width, &height, &left, &bottom, &right, &top) ==
           9) {
        struct msdf_glyph entry = { 1, atlas_x, atlas_y, width, height, left, bottom, right, top };
        atlas->glyphs[glyph] = entry;
    }
    fclose(file);
    snprintf(path, sizeof path, "%s/atlas.rgb", directory);
    file = fopen(path, "rb");
    texel_bytes = (size_t)atlas->width * (size_t)atlas->height * 3;
    atlas->texels = malloc(texel_bytes);
    if (!file || fread(atlas->texels, 1, texel_bytes, file) != texel_bytes) {
        return -1;
    }
    fclose(file);
    variant_count += 1;
    return 0;
}

int main(int argument_count, char **arguments)
{
    FILE *file;
    char path[1024], zoom_path[1024];
    int index;
    if (argument_count < 3 || argument_count > 3 + variant_limit) {
        fprintf(stderr, "usage: compare font.ttf out-dir [msdf-variant-dir...]\n");
        return 2;
    }
    file = fopen(arguments[1], "rb");
    if (!file) {
        return 2;
    }
    if (fread(font_data, 1, font_capacity, file) == 0 || !stbtt_InitFont(&font, font_data, 0)) {
        return 2;
    }
    fclose(file);
    for (index = 3; index < argument_count; index += 1) {
        if (load_variant(arguments[index])) {
            fprintf(stderr, "cannot load %s\n", arguments[index]);
            return 2;
        }
    }
    collect_glyph_set();
    count_kerning_pairs();
    report_coverage_atlases();
    time_rasterisation();
    snprintf(path, sizeof path, "%s/quality-1x.pgm", arguments[2]);
    snprintf(zoom_path, sizeof zoom_path, "%s/quality-1x-zoom.pgm", arguments[2]);
    render_sheet(path, zoom_path, 1, 740);
    snprintf(path, sizeof path, "%s/quality-2x.pgm", arguments[2]);
    snprintf(zoom_path, sizeof zoom_path, "%s/quality-2x-zoom.pgm", arguments[2]);
    render_sheet(path, zoom_path, 2, 620);
    return 0;
}
