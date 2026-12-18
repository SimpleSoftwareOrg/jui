#define _POSIX_C_SOURCE 199309L
#include "sdf.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define STBTT_malloc(size, context) arena_take(size)
#define STBTT_free(pointer, context) ((void)(pointer))
#define STB_TRUETYPE_IMPLEMENTATION

static void *arena_take(size_t size);

#include "stb_truetype.h"

enum {
    font_capacity = 4 * 1024 * 1024,
    arena_capacity = 256 * 1024,
    slot_limit = 64,
    cell_set_limit = 8,
    cell_bytes_limit = 4 * 1024 * 1024,
    field_kind_count = 3,
    field_bytes = sdf_side_limit * sdf_side_limit,
    glyph_limit = 65536,
    msdf_texel_limit = 1024 * 1024 * 3,
    line_width = 2400,
    line_rows = 160,
    label_width = 250,
    label_rows = 40,
    label_pixels = 13,
    sheet_width = label_width + 740,
    sheet_rows = 2600,
    zoom_factor = 4,
    zoom_offset = 118,
    zoom_width = 170,
    zoom_rows = 1400,
    method_limit = 6,
    line_gap = 8
};

enum method_kind { method_stb, method_browser, method_field, method_msdf };

struct cell_set {
    int size, width, height, origin_x, origin_y, count;
    int codepoints[slot_limit];
    long offsets[slot_limit];
};

struct field {
    int present, width, height, origin_x, origin_y;
    float pixels_per_em, range;
    unsigned char texels[field_bytes];
};

struct msdf_glyph {
    int present, atlas_x, atlas_y, atlas_width, atlas_height;
    float plane_left, plane_bottom, plane_right, plane_top;
};

struct ink {
    unsigned char *pixels;
    int width, height;
};

struct method {
    enum method_kind kind;
    int field_kind;
    const char *label;
};

struct line_metrics {
    long inked, solid, absolute_sum;
    int maximum;
};

static const char quality_text[] = "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω";
static const int ui_sizes[] = { 12, 14, 16, 24 };
static const char *const field_labels[field_kind_count] = { "SDF from fillText 32 px, 32/4", "SDF from fillText 64 px, 32/4",
                                                            "SDF from stb 64 px, 32/4" };
static unsigned char font_data[font_capacity];
static unsigned char arena_bytes[arena_capacity];
static size_t arena_used;
static stbtt_fontinfo font;
static struct cell_set cell_sets[cell_set_limit];
static int cell_set_count;
static unsigned char cell_bytes[cell_bytes_limit];
static struct field fields[field_kind_count][slot_limit];
static struct msdf_glyph msdf_glyphs[glyph_limit];
static unsigned char msdf_texels[msdf_texel_limit];
static int msdf_width, msdf_height, msdf_present;
static float msdf_glyph_pixels, msdf_pixel_range;
static struct method methods[method_limit];
static int method_count;
static unsigned char reference_pixels[line_width * line_rows];
static unsigned char candidate_pixels[line_width * line_rows];
static unsigned char band_pixels[line_width * line_rows];
static unsigned char sheet_pixels[sheet_width * sheet_rows];
static unsigned char zoom_pixels[zoom_width * zoom_factor * zoom_rows];
static unsigned char label_buffer[label_width * label_rows];
static unsigned char raster_buffer[field_bytes];

static void *arena_take(size_t size)
{
    size_t start = (arena_used + 15u) & ~(size_t)15u;
    if (start + size > arena_capacity) {
        return NULL;
    }
    arena_used = start + size;
    return arena_bytes + start;
}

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

static int read_file(const char *path, unsigned char *buffer, long capacity, long *length)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        return 0;
    }
    *length = (long)fread(buffer, 1, (size_t)capacity, file);
    fclose(file);
    return *length > 0;
}

static int load_cell_set(const char *directory, int size, long *used)
{
    struct cell_set *set = &cell_sets[cell_set_count];
    char path[1024];
    long length;
    int index;
    FILE *file;
    snprintf(path, sizeof path, "%s/cells-%d.txt", directory, size);
    file = fopen(path, "r");
    if (!file || fscanf(file, "%d %d %d %d %d", &set->width, &set->height, &set->origin_x, &set->origin_y,
                        &set->count) != 5 || set->count > slot_limit) {
        return 0;
    }
    for (index = 0; index < set->count; index += 1) {
        if (fscanf(file, "%d", &set->codepoints[index]) != 1) {
            return 0;
        }
        set->offsets[index] = *used + (long)index * set->width * set->height;
    }
    fclose(file);
    set->size = size;
    snprintf(path, sizeof path, "%s/cells-%d.bin", directory, size);
    if (!read_file(path, cell_bytes + *used, cell_bytes_limit - *used, &length)) {
        return 0;
    }
    *used += length;
    cell_set_count += 1;
    return 1;
}

static const struct cell_set *cell_set_for(int size)
{
    int index;
    for (index = 0; index < cell_set_count; index += 1) {
        if (cell_sets[index].size == size) {
            return &cell_sets[index];
        }
    }
    return NULL;
}

static int slot_of(int codepoint)
{
    int index;
    for (index = 0; index < cell_sets[0].count; index += 1) {
        if (cell_sets[0].codepoints[index] == codepoint) {
            return index;
        }
    }
    return -1;
}

static void store_field(struct field *target, const unsigned char *coverage, const struct cell_set *set, int factor)
{
    struct sdf_tile tile = { coverage, set->width, set->height, set->width, factor, 4.0f };
    target->present = sdf_build(&tile, target->texels, set->width / factor);
    target->width = set->width / factor;
    target->height = set->height / factor;
    target->origin_x = set->origin_x / factor;
    target->origin_y = set->origin_y / factor;
    target->pixels_per_em = (float)set->size / (float)factor;
    target->range = 4.0f;
}

static void rasterise_stb_cell(const struct cell_set *set, int codepoint)
{
    float scale = stbtt_ScaleForMappingEmToPixels(&font, (float)set->size);
    int glyph = stbtt_FindGlyphIndex(&font, codepoint), left, top, right, bottom;
    memset(raster_buffer, 0, sizeof raster_buffer);
    arena_used = 0;
    stbtt_GetGlyphBitmapBox(&font, glyph, scale, scale, &left, &top, &right, &bottom);
    if (right <= left || bottom <= top || set->origin_x + left < 0 || set->origin_y + top < 0 ||
        set->origin_x + right > set->width || set->origin_y + bottom > set->height) {
        return;
    }
    stbtt_MakeGlyphBitmap(&font, raster_buffer + (set->origin_y + top) * set->width + set->origin_x + left,
                          right - left, bottom - top, set->width, scale, scale, glyph);
}

static double seconds_now(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec * 1e-9;
}

static void build_fields(void)
{
    const struct cell_set *small = cell_set_for(32), *large = cell_set_for(64);
    double start, browser_seconds = 0.0;
    int slot;
    for (slot = 0; small && large && slot < large->count; slot += 1) {
        store_field(&fields[0][slot], cell_bytes + small->offsets[slot], small, 1);
        start = seconds_now();
        store_field(&fields[1][slot], cell_bytes + large->offsets[slot], large, 2);
        browser_seconds += seconds_now() - start;
        rasterise_stb_cell(large, large->codepoints[slot]);
        store_field(&fields[2][slot], raster_buffer, large, 2);
    }
    if (large) {
        printf("{\"kind\": \"host_sdf_time\", \"raster_px\": 64, \"factor\": 2, \"tile\": [%d, %d], \"glyphs\": %d, "
               "\"microseconds_per_glyph\": %.1f, \"scratch_bytes\": %d}\n", large->width, large->height, large->count,
               browser_seconds * 1e6 / large->count, sdf_scratch_bytes());
    }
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

static void stamp_stb(struct ink *ink, int glyph, float scale, int origin_x, int baseline)
{
    int left, top, right, bottom, row, column;
    stbtt_GetGlyphBitmapBox(&font, glyph, scale, scale, &left, &top, &right, &bottom);
    if (right <= left || bottom <= top || (right - left) * (bottom - top) > field_bytes) {
        return;
    }
    arena_used = 0;
    stbtt_MakeGlyphBitmap(&font, raster_buffer, right - left, bottom - top, right - left, scale, scale, glyph);
    for (row = 0; row < bottom - top; row += 1) {
        for (column = 0; column < right - left; column += 1) {
            add_ink(ink, origin_x + left + column, baseline + top + row, raster_buffer[row * (right - left) + column]);
        }
    }
}

static void stamp_cell(struct ink *ink, const struct cell_set *set, int slot, int origin_x, int baseline)
{
    const unsigned char *pixels = cell_bytes + set->offsets[slot];
    int row, column;
    for (row = 0; row < set->height; row += 1) {
        for (column = 0; column < set->width; column += 1) {
            add_ink(ink, origin_x - set->origin_x + column, baseline - set->origin_y + row,
                    pixels[row * set->width + column]);
        }
    }
}

static float field_texel(const struct field *source, int column, int row)
{
    if (column < 0 || row < 0 || column >= source->width || row >= source->height) {
        return 0.0f;
    }
    return (float)source->texels[row * source->width + column] / 255.0f;
}

static float field_sample(const struct field *source, float field_x, float field_y)
{
    float shifted_x = field_x - 0.5f, shifted_y = field_y - 0.5f;
    int left = (int)floorf(shifted_x), top = (int)floorf(shifted_y);
    float weight_x = shifted_x - (float)left, weight_y = shifted_y - (float)top;
    float upper = field_texel(source, left, top) * (1.0f - weight_x) + field_texel(source, left + 1, top) * weight_x;
    float lower = field_texel(source, left, top + 1) * (1.0f - weight_x) +
                  field_texel(source, left + 1, top + 1) * weight_x;
    return upper * (1.0f - weight_y) + lower * weight_y;
}

static void stamp_field(struct ink *ink, const struct field *source, int size, int origin_x, int baseline)
{
    float scale = (float)size / source->pixels_per_em, coverage;
    int first_column = (int)floorf((float)origin_x - (float)source->origin_x * scale);
    int last_column = (int)ceilf((float)origin_x + (float)(source->width - source->origin_x) * scale);
    int first_row = (int)floorf((float)baseline - (float)source->origin_y * scale);
    int last_row = (int)ceilf((float)baseline + (float)(source->height - source->origin_y) * scale);
    int row, column;
    if (!source->present) {
        return;
    }
    for (row = first_row; row < last_row; row += 1) {
        for (column = first_column; column < last_column; column += 1) {
            coverage = (field_sample(source, ((float)column + 0.5f - (float)origin_x) / scale + (float)source->origin_x,
                                     ((float)row + 0.5f - (float)baseline) / scale + (float)source->origin_y) -
                        0.5f) * source->range * scale + 0.5f;
            coverage = coverage < 0.0f ? 0.0f : coverage > 1.0f ? 1.0f : coverage;
            add_ink(ink, column, row, (int)(coverage * 255.0f + 0.5f));
        }
    }
}

static float median_of_three(float first, float second, float third)
{
    return fmaxf(fminf(first, second), fminf(fmaxf(first, second), third));
}

static float msdf_texel(int column, int row, int channel)
{
    column = column < 0 ? 0 : column >= msdf_width ? msdf_width - 1 : column;
    row = row < 0 ? 0 : row >= msdf_height ? msdf_height - 1 : row;
    return (float)msdf_texels[(row * msdf_width + column) * 3 + channel] / 255.0f;
}

static float msdf_distance(float atlas_x, float atlas_y)
{
    float shifted_x = atlas_x - 0.5f, shifted_y = atlas_y - 0.5f, mixed[3], upper, lower;
    int left = (int)floorf(shifted_x), top = (int)floorf(shifted_y), channel;
    float weight_x = shifted_x - (float)left, weight_y = shifted_y - (float)top;
    for (channel = 0; channel < 3; channel += 1) {
        upper = msdf_texel(left, top, channel) +
                (msdf_texel(left + 1, top, channel) - msdf_texel(left, top, channel)) * weight_x;
        lower = msdf_texel(left, top + 1, channel) +
                (msdf_texel(left + 1, top + 1, channel) - msdf_texel(left, top + 1, channel)) * weight_x;
        mixed[channel] = upper + (lower - upper) * weight_y;
    }
    return median_of_three(mixed[0], mixed[1], mixed[2]);
}

static void stamp_msdf(struct ink *ink, int glyph, float size, int origin_x, int baseline)
{
    const struct msdf_glyph *entry = &msdf_glyphs[glyph];
    float left, right, top, bottom, local_x, local_y, coverage, screen_range = msdf_pixel_range * size / msdf_glyph_pixels;
    int column, row;
    if (!entry->present) {
        return;
    }
    left = (float)origin_x + entry->plane_left * size;
    right = (float)origin_x + entry->plane_right * size;
    top = (float)baseline - entry->plane_top * size;
    bottom = (float)baseline - entry->plane_bottom * size;
    for (row = (int)floorf(top); row < (int)ceilf(bottom); row += 1) {
        for (column = (int)floorf(left); column < (int)ceilf(right); column += 1) {
            local_x = ((float)column + 0.5f - left) / (right - left);
            local_y = ((float)row + 0.5f - top) / (bottom - top);
            if (local_x < 0.0f || local_x > 1.0f || local_y < 0.0f || local_y > 1.0f) {
                continue;
            }
            coverage = (msdf_distance((float)entry->atlas_x + local_x * (float)entry->atlas_width,
                                      (float)entry->atlas_y + local_y * (float)entry->atlas_height) - 0.5f) *
                           screen_range + 0.5f;
            coverage = coverage < 0.0f ? 0.0f : coverage > 1.0f ? 1.0f : coverage;
            add_ink(ink, column, row, (int)(coverage * 255.0f + 0.5f));
        }
    }
}

static void stamp_glyph(struct ink *ink, const struct method *method, unsigned codepoint, int glyph, int size,
                        int origin_x, int baseline)
{
    const struct cell_set *set = cell_set_for(size);
    int slot = slot_of((int)codepoint);
    if (method->kind == method_stb) {
        stamp_stb(ink, glyph, stbtt_ScaleForMappingEmToPixels(&font, (float)size), origin_x, baseline);
    } else if (method->kind == method_browser && set && slot >= 0) {
        stamp_cell(ink, set, slot, origin_x, baseline);
    } else if (method->kind == method_field && slot >= 0) {
        stamp_field(ink, &fields[method->field_kind][slot], size, origin_x, baseline);
    } else if (method->kind == method_msdf) {
        stamp_msdf(ink, glyph, (float)size, origin_x, baseline);
    }
}

static void draw_text(struct ink *ink, const struct method *method, const char *text, int size, int left, int baseline)
{
    float scale = stbtt_ScaleForMappingEmToPixels(&font, (float)size), pen = (float)left;
    int previous = 0, offset = 0, advance, bearing, glyph;
    unsigned codepoint;
    while (text[offset]) {
        offset += decode_utf8(text, offset, &codepoint);
        glyph = stbtt_FindGlyphIndex(&font, (int)codepoint);
        if (previous) {
            pen += scale * (float)stbtt_GetGlyphKernAdvance(&font, previous, glyph);
        }
        if (codepoint != ' ') {
            stamp_glyph(ink, method, codepoint, glyph, size, (int)(pen + 0.5f), baseline);
        }
        stbtt_GetGlyphHMetrics(&font, glyph, &advance, &bearing);
        pen += scale * (float)advance;
        previous = glyph;
    }
}

static void measure_line(struct line_metrics *metrics, const struct ink *reference, const struct ink *candidate,
                         long *reference_ink, long *candidate_ink)
{
    int index, delta;
    memset(metrics, 0, sizeof *metrics);
    *reference_ink = 0;
    *candidate_ink = 0;
    for (index = 0; index < reference->width * reference->height; index += 1) {
        *reference_ink += reference->pixels[index];
        *candidate_ink += candidate->pixels[index];
        if (!reference->pixels[index] && !candidate->pixels[index]) {
            continue;
        }
        delta = abs((int)reference->pixels[index] - (int)candidate->pixels[index]);
        metrics->inked += 1;
        metrics->absolute_sum += delta;
        metrics->solid += candidate->pixels[index] > 204;
        metrics->maximum = delta > metrics->maximum ? delta : metrics->maximum;
    }
}

static void print_quality(int scale_factor, int css_px, const struct method *method, const struct ink *reference,
                          const struct ink *candidate)
{
    struct line_metrics metrics;
    long reference_ink, candidate_ink, inked;
    measure_line(&metrics, reference, candidate, &reference_ink, &candidate_ink);
    inked = metrics.inked ? metrics.inked : 1;
    printf("{\"kind\": \"quality\", \"scale\": %d, \"css_px\": %d, \"device_px\": %d, \"method\": \"%s\", "
           "\"mean_difference_vs_stb\": %.2f, \"maximum_difference_vs_stb\": %d, \"ink_ratio_vs_stb\": %.4f, "
           "\"solid_share\": %.3f}\n", scale_factor, css_px, css_px * scale_factor, method->label,
           (double)metrics.absolute_sum / (double)inked, metrics.maximum,
           (double)candidate_ink / (double)(reference_ink ? reference_ink : 1), (double)metrics.solid / (double)inked);
}

static int line_height_for(int size)
{
    return size * 4 / 3 + 6;
}

static void subtract_into(struct ink *target, int left, int top, const unsigned char *source, int width, int height,
                          int stride)
{
    int row, column, value, index;
    for (row = 0; row < height && top + row < target->height; row += 1) {
        for (column = 0; column < width && left + column < target->width; column += 1) {
            index = (top + row) * target->width + left + column;
            value = target->pixels[index] - source[row * stride + column];
            target->pixels[index] = (unsigned char)(value < 0 ? 0 : value);
        }
    }
}

static void draw_label(struct ink *sheet, const char *text, int baseline)
{
    struct ink label = { label_buffer, label_width, label_rows };
    struct method plain = { method_stb, 0, "" };
    memset(label_buffer, 0, sizeof label_buffer);
    draw_text(&label, &plain, text, label_pixels, 4, 24);
    subtract_into(sheet, 0, baseline - 24, label_buffer, label_width, label_rows, label_width);
}

static void zoom_band(struct ink *zoom, const unsigned char *band, int band_height, int zoom_top)
{
    int row, column;
    for (row = 0; row < band_height * zoom_factor && zoom_top + row < zoom->height; row += 1) {
        for (column = 0; column < zoom->width; column += 1) {
            zoom->pixels[(zoom_top + row) * zoom->width + column] =
                (unsigned char)(255 - band[(row / zoom_factor) * line_width + zoom_offset + column / zoom_factor]);
        }
    }
}

static int write_pgm(const char *path, const struct ink *image)
{
    FILE *file = fopen(path, "wb");
    if (!file) {
        return 0;
    }
    fprintf(file, "P5\n%d %d\n255\n", image->width, image->height);
    fwrite(image->pixels, 1, (size_t)(image->width * image->height), file);
    fclose(file);
    return 1;
}

static int sheet_height(int scale_factor)
{
    int size_index, height = line_gap;
    for (size_index = 0; size_index < 4; size_index += 1) {
        height += line_height_for(ui_sizes[size_index] * scale_factor) * method_count;
    }
    return height;
}

static void render_line(struct ink *sheet, struct ink *zoom, int scale_factor, int size_index, int method_index,
                        int *top, int *zoom_top)
{
    int size = ui_sizes[size_index] * scale_factor, baseline = size + 6, band_height = line_height_for(size);
    struct ink reference = { reference_pixels, line_width, size * 2 + 12 };
    struct ink candidate = { candidate_pixels, line_width, size * 2 + 12 };
    char label[96];
    memset(reference_pixels, 0, sizeof reference_pixels);
    memset(candidate_pixels, 0, sizeof candidate_pixels);
    draw_text(&reference, &methods[0], quality_text, size, 0, baseline);
    draw_text(&candidate, &methods[method_index], quality_text, size, 0, baseline);
    print_quality(scale_factor, ui_sizes[size_index], &methods[method_index], &reference, &candidate);
    memcpy(band_pixels, candidate_pixels + (baseline - size - 3) * line_width, (size_t)(band_height * line_width));
    subtract_into(sheet, label_width, *top, band_pixels, sheet_width - label_width, band_height, line_width);
    if (size_index == 0) {
        zoom_band(zoom, band_pixels, band_height, *zoom_top);
        *zoom_top += band_height * zoom_factor;
    }
    snprintf(label, sizeof label, scale_factor == 1 ? "%s, %d px" : "%s, %d px @2x", methods[method_index].label,
             ui_sizes[size_index]);
    draw_label(sheet, label, *top + size + 3);
    *top += band_height;
}

static void render_sheet(const char *directory, int scale_factor)
{
    struct ink sheet = { sheet_pixels, sheet_width, sheet_height(scale_factor) };
    struct ink zoom = { zoom_pixels, zoom_width * zoom_factor,
                        line_height_for(ui_sizes[0] * scale_factor) * method_count * zoom_factor };
    int size_index, method_index, top = line_gap / 2, zoom_top = 0;
    char path[1024];
    if (sheet.height > sheet_rows || zoom.height > zoom_rows) {
        return;
    }
    memset(sheet_pixels, 255, sizeof sheet_pixels);
    memset(zoom_pixels, 255, sizeof zoom_pixels);
    for (size_index = 0; size_index < 4; size_index += 1) {
        for (method_index = 0; method_index < method_count; method_index += 1) {
            render_line(&sheet, &zoom, scale_factor, size_index, method_index, &top, &zoom_top);
        }
    }
    snprintf(path, sizeof path, "%s/quality-%dx.pgm", directory, scale_factor);
    write_pgm(path, &sheet);
    snprintf(path, sizeof path, "%s/quality-%dx-zoom.pgm", directory, scale_factor);
    write_pgm(path, &zoom);
}

static int load_msdf(const char *directory)
{
    char path[1024], label[64];
    int glyph, atlas_x, atlas_y, width, height;
    float left, bottom, right, top;
    long length;
    FILE *file;
    snprintf(path, sizeof path, "%s/glyphs.txt", directory);
    file = fopen(path, "r");
    if (!file || fscanf(file, "%63s %d %d %f %f", label, &msdf_width, &msdf_height, &msdf_glyph_pixels,
                        &msdf_pixel_range) != 5 || msdf_width * msdf_height * 3 > msdf_texel_limit) {
        return 0;
    }
    while (fscanf(file, "%d %d %d %d %d %f %f %f %f", &glyph, &atlas_x, &atlas_y, &width, &height, &left, &bottom,
                  &right, &top) == 9) {
        if (glyph >= 0 && glyph < glyph_limit) {
            struct msdf_glyph entry = { 1, atlas_x, atlas_y, width, height, left, bottom, right, top };
            msdf_glyphs[glyph] = entry;
        }
    }
    fclose(file);
    snprintf(path, sizeof path, "%s/atlas.rgb", directory);
    msdf_present = read_file(path, msdf_texels, msdf_texel_limit, &length);
    return msdf_present;
}

static void add_method(enum method_kind kind, int field_kind, const char *label)
{
    struct method entry = { kind, field_kind, label };
    methods[method_count++] = entry;
}

static int open_font(const char *path)
{
    long length;
    return read_file(path, font_data, font_capacity, &length) &&
           stbtt_InitFont(&font, font_data, stbtt_GetFontOffsetForIndex(font_data, 0));
}

static int load_cells(const char *directory)
{
    static const int sizes[] = { 12, 14, 16, 24, 28, 32, 48, 64 };
    long used = 0;
    int index;
    for (index = 0; index < (int)(sizeof sizes / sizeof sizes[0]); index += 1) {
        if (!load_cell_set(directory, sizes[index], &used)) {
            return 0;
        }
    }
    return 1;
}

int main(int argument_count, char **arguments)
{
    int kind;
    if (argument_count < 4 || argument_count > 5) {
        fprintf(stderr, "usage: quality font.ttf cell-dir out-dir [msdf-dir]\n");
        return 2;
    }
    if (!open_font(arguments[1]) || !load_cells(arguments[2])) {
        fprintf(stderr, "cannot load the font or the cells\n");
        return 2;
    }
    if (argument_count == 5 && !load_msdf(arguments[4])) {
        fprintf(stderr, "cannot load %s\n", arguments[4]);
        return 2;
    }
    build_fields();
    add_method(method_stb, 0, "stb coverage");
    add_method(method_browser, 0, "fillText coverage");
    for (kind = 0; kind < field_kind_count; kind += 1) {
        add_method(method_field, kind, field_labels[kind]);
    }
    if (msdf_present) {
        add_method(method_msdf, 0, "MSDF LUI fontc 32/4, fixed");
    }
    render_sheet(arguments[3], 1);
    render_sheet(arguments[3], 2);
    return 0;
}
