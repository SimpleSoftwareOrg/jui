#include <stdio.h>
#include <string.h>

#define STBTT_malloc(size, context) arena_take(size)
#define STBTT_free(pointer, context) ((void)(pointer))
#define STB_TRUETYPE_IMPLEMENTATION

static void *arena_take(size_t size);

#include "stb_truetype.h"

enum {
    font_capacity = 48 * 1024 * 1024,
    arena_capacity = 256 * 1024,
    bitmap_side = 128,
    probe_pixels = 32
};

static const char sample_text[] = "Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω";
static unsigned char font_data[font_capacity];
static unsigned char arena_bytes[arena_capacity];
static unsigned char glyph_bitmap[bitmap_side * bitmap_side];
static size_t arena_used;
static size_t arena_peak;

static void *arena_take(size_t size)
{
    size_t start = (arena_used + 15u) & ~(size_t)15u;
    if (start + size > arena_capacity) {
        return NULL;
    }
    arena_used = start + size;
    arena_peak = arena_used > arena_peak ? arena_used : arena_peak;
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

static long glyph_ink(const stbtt_fontinfo *font, int glyph, float scale)
{
    int left, top, right, bottom, index;
    long ink = 0;
    stbtt_GetGlyphBitmapBox(font, glyph, scale, scale, &left, &top, &right, &bottom);
    if (right <= left || bottom <= top || right - left > bitmap_side || bottom - top > bitmap_side) {
        return 0;
    }
    arena_used = 0;
    stbtt_MakeGlyphBitmap(font, glyph_bitmap, right - left, bottom - top, right - left, scale, scale, glyph);
    for (index = 0; index < (right - left) * (bottom - top); index += 1) {
        ink += glyph_bitmap[index];
    }
    return ink;
}

static void probe_sample(const stbtt_fontinfo *font, int *mapped, int *inked, long *ink)
{
    float scale = stbtt_ScaleForMappingEmToPixels(font, (float)probe_pixels);
    int offset = 0, glyph;
    unsigned codepoint;
    long glyph_total;
    while (sample_text[offset]) {
        offset += decode_utf8(sample_text, offset, &codepoint);
        if (codepoint == ' ') {
            continue;
        }
        glyph = stbtt_FindGlyphIndex(font, (int)codepoint);
        *mapped += glyph != 0;
        glyph_total = glyph ? glyph_ink(font, glyph, scale) : 0;
        *inked += glyph_total > 0;
        *ink += glyph_total;
    }
}

static void probe_font(const char *label, const char *path)
{
    stbtt_fontinfo font;
    FILE *file = fopen(path, "rb");
    long length = file ? (long)fread(font_data, 1, font_capacity, file) : 0;
    int faces, opened, mapped = 0, inked = 0, kerning = 0;
    long ink = 0;
    if (file) {
        fclose(file);
    }
    faces = length > 0 ? stbtt_GetNumberOfFonts(font_data) : 0;
    arena_peak = 0;
    opened = faces > 0 && stbtt_InitFont(&font, font_data, stbtt_GetFontOffsetForIndex(font_data, 0));
    if (opened) {
        probe_sample(&font, &mapped, &inked, &ink);
        kerning = stbtt_GetCodepointKernAdvance(&font, 'A', 'V');
    }
    printf("{\"label\": \"%s\", \"bytes\": %ld, \"faces\": %d, \"stb_opened\": %d, \"sample_mapped\": %d, "
           "\"sample_inked\": %d, \"sample_ink_32px\": %ld, \"kern_AV_units\": %d, \"arena_peak\": %zu}\n", label,
           length, faces, opened, mapped, inked, ink, kerning, arena_peak);
}

int main(int argument_count, char **arguments)
{
    int index;
    if (argument_count < 3 || argument_count % 2 == 0) {
        fprintf(stderr, "usage: probe label font [label font...]\n");
        return 2;
    }
    for (index = 1; index + 1 < argument_count; index += 2) {
        probe_font(arguments[index], arguments[index + 1]);
    }
    return 0;
}
