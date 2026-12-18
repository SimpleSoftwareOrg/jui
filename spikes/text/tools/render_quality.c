#include "arena.h"
#include "stb_truetype.h"
#include <freetype/freetype.h>
#include <stdio.h>
#include <string.h>

enum {
    font_capacity = 4 * 1024 * 1024,
    arena_size = 4 * 1024 * 1024,
    label_width = 250,
    image_width = 740,
    line_gap = 8,
    mode_count = 4,
    size_count = 3,
    zoom_factor = 4,
    zoom_width = 170,
    zoom_offset = 118,
    label_pixels = 13
};

enum rasteriser_mode { mode_stb, mode_freetype_unhinted, mode_freetype_bytecode, mode_freetype_light };

struct canvas {
    unsigned char *pixels;
    int width;
    int height;
};

struct face_set {
    stbtt_fontinfo stb_font;
    FT_Library library;
    FT_Face freetype_face;
};

static const char quality_text[] = "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω";
static const char *const mode_labels[mode_count] = {
    "stb_truetype", "FreeType, no hinting", "FreeType, bytecode v40", "FreeType, light autohint"
};
static const int pixel_sizes[size_count] = { 12, 14, 16 };
static unsigned char font_data[font_capacity];
static unsigned char arena_memory[arena_size];
static unsigned char image_pixels[image_width * 600];
static unsigned char zoom_pixels[zoom_width * zoom_factor * 600 * zoom_factor];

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

static void blend_coverage(struct canvas *canvas, int x, int y, int coverage)
{
    int ink;
    if (x < 0 || y < 0 || x >= canvas->width || y >= canvas->height) {
        return;
    }
    ink = (255 - canvas->pixels[y * canvas->width + x]) + coverage;
    canvas->pixels[y * canvas->width + x] = (unsigned char)(255 - (ink > 255 ? 255 : ink));
}

static void blit(struct canvas *canvas, const unsigned char *source, int width, int height, int pitch, int left, int top)
{
    int row, column;
    for (row = 0; row < height; row += 1) {
        for (column = 0; column < width; column += 1) {
            blend_coverage(canvas, left + column, top + row, source[row * pitch + column]);
        }
    }
}

static void draw_stb_text(struct canvas *canvas, stbtt_fontinfo *font, const char *text, int pixel_size, int left,
                          int baseline)
{
    static unsigned char glyph_pixels[128 * 128];
    float scale = stbtt_ScaleForMappingEmToPixels(font, (float)pixel_size);
    float pen = (float)left;
    int previous = 0, offset = 0, advance, bearing, left_edge, top_edge, right_edge, bottom_edge, glyph;
    unsigned codepoint;
    while (text[offset]) {
        offset += decode_utf8(text, offset, &codepoint);
        glyph = stbtt_FindGlyphIndex(font, (int)codepoint);
        if (previous) {
            pen += scale * (float)stbtt_GetGlyphKernAdvance(font, previous, glyph);
        }
        stbtt_GetGlyphBitmapBox(font, glyph, scale, scale, &left_edge, &top_edge, &right_edge, &bottom_edge);
        if (right_edge > left_edge && bottom_edge > top_edge && right_edge - left_edge <= 128 &&
            bottom_edge - top_edge <= 128) {
            stbtt_MakeGlyphBitmap(font, glyph_pixels, right_edge - left_edge, bottom_edge - top_edge, 128, scale, scale,
                                  glyph);
            blit(canvas, glyph_pixels, right_edge - left_edge, bottom_edge - top_edge, 128,
                 (int)(pen + 0.5f) + left_edge, baseline + top_edge);
        }
        stbtt_GetGlyphHMetrics(font, glyph, &advance, &bearing);
        pen += scale * (float)advance;
        previous = glyph;
    }
}

static int freetype_flags(enum rasteriser_mode mode)
{
    if (mode == mode_freetype_unhinted) {
        return FT_LOAD_NO_HINTING;
    }
    if (mode == mode_freetype_light) {
        return FT_LOAD_TARGET_LIGHT | FT_LOAD_FORCE_AUTOHINT;
    }
    return FT_LOAD_TARGET_NORMAL;
}

static void draw_freetype_text(struct canvas *canvas, FT_Face face, enum rasteriser_mode mode, int pixel_size,
                               int left, int baseline)
{
    long pen = (long)left * 64;
    unsigned previous = 0, glyph, codepoint;
    int offset = 0;
    FT_Vector kerning;
    FT_GlyphSlot slot = face->glyph;
    FT_Set_Pixel_Sizes(face, 0, (FT_UInt)pixel_size);
    while (quality_text[offset]) {
        offset += decode_utf8(quality_text, offset, &codepoint);
        glyph = FT_Get_Char_Index(face, codepoint);
        if (previous && FT_Get_Kerning(face, previous, glyph, FT_KERNING_DEFAULT, &kerning) == 0) {
            pen += kerning.x;
        }
        if (FT_Load_Glyph(face, glyph, freetype_flags(mode) | FT_LOAD_RENDER) == 0) {
            blit(canvas, slot->bitmap.buffer, (int)slot->bitmap.width, (int)slot->bitmap.rows, slot->bitmap.pitch,
                 (int)((pen + 32) >> 6) + slot->bitmap_left, baseline - slot->bitmap_top);
            pen += slot->advance.x;
        }
        previous = glyph;
    }
}

static void draw_line(struct canvas *canvas, struct face_set *faces, enum rasteriser_mode mode, int pixel_size,
                      int baseline)
{
    char label[64];
    snprintf(label, sizeof label, "%s, %d px", mode_labels[mode], pixel_size);
    draw_stb_text(canvas, &faces->stb_font, label, label_pixels, 4, baseline);
    if (mode == mode_stb) {
        draw_stb_text(canvas, &faces->stb_font, quality_text, pixel_size, label_width, baseline);
    } else {
        draw_freetype_text(canvas, faces->freetype_face, mode, pixel_size, label_width, baseline);
    }
}

enum { compare_side = 96, compare_origin_x = 24, compare_origin_y = 72 };

struct glyph_difference {
    long absolute_sum;
    long inked_pixels;
    int maximum;
};

static void stamp_stb(unsigned char *target, stbtt_fontinfo *font, int glyph, int pixel_size)
{
    static unsigned char glyph_pixels[compare_side * compare_side];
    float scale = stbtt_ScaleForMappingEmToPixels(font, (float)pixel_size);
    int left_edge, top_edge, right_edge, bottom_edge, row, column;
    stbtt_GetGlyphBitmapBox(font, glyph, scale, scale, &left_edge, &top_edge, &right_edge, &bottom_edge);
    if (right_edge <= left_edge || bottom_edge <= top_edge || right_edge - left_edge > 64 ||
        bottom_edge - top_edge > 64) {
        return;
    }
    stbtt_MakeGlyphBitmap(font, glyph_pixels, right_edge - left_edge, bottom_edge - top_edge, compare_side, scale,
                          scale, glyph);
    for (row = 0; row < bottom_edge - top_edge; row += 1) {
        for (column = 0; column < right_edge - left_edge; column += 1) {
            target[(compare_origin_y + top_edge + row) * compare_side + compare_origin_x + left_edge + column] =
                glyph_pixels[row * compare_side + column];
        }
    }
}

static void stamp_freetype(unsigned char *target, FT_Face face, unsigned glyph, int pixel_size)
{
    FT_GlyphSlot slot = face->glyph;
    unsigned row, column;
    FT_Set_Pixel_Sizes(face, 0, (FT_UInt)pixel_size);
    if (FT_Load_Glyph(face, glyph, FT_LOAD_NO_HINTING | FT_LOAD_RENDER) || slot->bitmap.width > 64 ||
        slot->bitmap.rows > 64) {
        return;
    }
    for (row = 0; row < slot->bitmap.rows; row += 1) {
        for (column = 0; column < slot->bitmap.width; column += 1) {
            target[(compare_origin_y - slot->bitmap_top + (int)row) * compare_side + compare_origin_x +
                   slot->bitmap_left + (int)column] = slot->bitmap.buffer[(int)row * slot->bitmap.pitch + (int)column];
        }
    }
}

static void accumulate_difference(struct glyph_difference *difference, const unsigned char *left,
                                  const unsigned char *right)
{
    int index, delta;
    for (index = 0; index < compare_side * compare_side; index += 1) {
        delta = left[index] > right[index] ? left[index] - right[index] : right[index] - left[index];
        difference->absolute_sum += delta;
        difference->inked_pixels += left[index] || right[index];
        if (delta > difference->maximum) {
            difference->maximum = delta;
        }
    }
}

static void compare_rasterisers(struct face_set *faces, int pixel_size)
{
    static unsigned char stb_canvas[compare_side * compare_side];
    static unsigned char freetype_canvas[compare_side * compare_side];
    struct glyph_difference difference = { 0, 0, 0 };
    unsigned codepoint;
    int offset = 0, glyph_count = 0;
    while (quality_text[offset]) {
        offset += decode_utf8(quality_text, offset, &codepoint);
        memset(stb_canvas, 0, sizeof stb_canvas);
        memset(freetype_canvas, 0, sizeof freetype_canvas);
        stamp_stb(stb_canvas, &faces->stb_font, stbtt_FindGlyphIndex(&faces->stb_font, (int)codepoint), pixel_size);
        stamp_freetype(freetype_canvas, faces->freetype_face, FT_Get_Char_Index(faces->freetype_face, codepoint),
                       pixel_size);
        accumulate_difference(&difference, stb_canvas, freetype_canvas);
        glyph_count += 1;
    }
    printf("{\"size\": %d, \"glyphs\": %d, \"inked_pixels\": %ld, \"mean_difference_per_inked_pixel\": %.2f, "
           "\"maximum_difference\": %d}\n", pixel_size, glyph_count, difference.inked_pixels,
           (double)difference.absolute_sum / (double)(difference.inked_pixels ? difference.inked_pixels : 1),
           difference.maximum);
}

static int write_pgm(const char *path, const struct canvas *canvas)
{
    FILE *file = fopen(path, "wb");
    if (!file) {
        return -1;
    }
    fprintf(file, "P5\n%d %d\n255\n", canvas->width, canvas->height);
    fwrite(canvas->pixels, 1, (size_t)(canvas->width * canvas->height), file);
    fclose(file);
    return 0;
}

static void zoom_rows(struct canvas *zoom, const struct canvas *source, int source_top, int rows, int zoom_top)
{
    int row, column;
    for (row = 0; row < rows * zoom_factor; row += 1) {
        for (column = 0; column < zoom->width; column += 1) {
            zoom->pixels[(zoom_top + row) * zoom->width + column] =
                source->pixels[(source_top + row / zoom_factor) * source->width + label_width + zoom_offset +
                               column / zoom_factor];
        }
    }
}

static int load_faces(struct face_set *faces, const char *path)
{
    FILE *file = fopen(path, "rb");
    int size;
    if (!file) {
        return -1;
    }
    size = (int)fread(font_data, 1, font_capacity, file);
    fclose(file);
    jui_arena_reset(arena_memory, arena_size);
    if (!stbtt_InitFont(&faces->stb_font, font_data, 0) || FT_Init_FreeType(&faces->library)) {
        return -1;
    }
    return FT_New_Memory_Face(faces->library, font_data, size, 0, &faces->freetype_face) ? -1 : 0;
}

int main(int argument_count, char **arguments)
{
    struct face_set faces;
    struct canvas image = { image_pixels, image_width, 0 };
    struct canvas zoom = { zoom_pixels, zoom_width * zoom_factor, 0 };
    int mode, size, baseline = 0, line_height;
    if (argument_count != 4 || load_faces(&faces, arguments[1])) {
        fprintf(stderr, "usage: render_quality font.ttf image.pgm zoom.pgm\n");
        return 2;
    }
    image.height = 0;
    for (mode = 0; mode < mode_count; mode += 1) {
        for (size = 0; size < size_count; size += 1) {
            image.height += pixel_sizes[size] + line_gap;
        }
    }
    image.height += line_gap;
    memset(image_pixels, 255, sizeof image_pixels);
    zoom.height = 0;
    for (mode = 0; mode < mode_count; mode += 1) {
        for (size = 0; size < size_count; size += 1) {
            line_height = pixel_sizes[size] + line_gap;
            baseline += line_height;
            draw_line(&image, &faces, (enum rasteriser_mode)mode, pixel_sizes[size], baseline - line_gap / 2 - 2);
            if (size == 0) {
                zoom_rows(&zoom, &image, baseline - line_height + 2, line_height, zoom.height);
                zoom.height += line_height * zoom_factor;
            }
        }
    }
    for (size = 0; size < size_count; size += 1) {
        compare_rasterisers(&faces, pixel_sizes[size]);
    }
    return write_pgm(arguments[2], &image) || write_pgm(arguments[3], &zoom);
}
