#include "sdf.h"
#include <stddef.h>

#define STBTT_ifloor(value) ((int)__builtin_floor(value))
#define STBTT_iceil(value) ((int)__builtin_ceil(value))
#define STBTT_sqrt(value) __builtin_sqrt(value)
#define STBTT_pow(base, exponent) __builtin_pow(base, exponent)
#define STBTT_fmod(value, divisor) __builtin_fmod(value, divisor)
#define STBTT_cos(value) __builtin_cos(value)
#define STBTT_acos(value) __builtin_acos(value)
#define STBTT_fabs(value) __builtin_fabs(value)
#define STBTT_malloc(size, context) arena_take(size)
#define STBTT_free(pointer, context) ((void)(pointer))
#define STBTT_assert(condition) ((void)0)
#define STBTT_strlen(text) __builtin_strlen(text)
#define STBTT_memcpy __builtin_memcpy
#define STBTT_memset __builtin_memset
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION

static void *arena_take(unsigned long size);

#include "stb_truetype.h"

enum {
    font_capacity = 1024 * 1024,
    arena_capacity = 96 * 1024,
    bitmap_side = 256
};

static unsigned char font_bytes[font_capacity];
static unsigned char arena_bytes[arena_capacity];
static unsigned long arena_used;
static unsigned long arena_peak;
static unsigned char glyph_bitmap[bitmap_side * bitmap_side];
static unsigned char coverage_input[sdf_side_limit * sdf_side_limit];
static unsigned char field_output[sdf_side_limit * sdf_side_limit];
static stbtt_fontinfo font_info;

static void *arena_take(unsigned long size)
{
    unsigned long start = (arena_used + 15ul) & ~15ul;
    if (start + size > arena_capacity) {
        return 0;
    }
    arena_used = start + size;
    arena_peak = arena_used > arena_peak ? arena_used : arena_peak;
    return arena_bytes + start;
}

__attribute__((export_name("coverage_address"))) unsigned char *coverage_address(void)
{
    return coverage_input;
}

__attribute__((export_name("field_address"))) unsigned char *field_address(void)
{
    return field_output;
}

__attribute__((export_name("font_address"))) unsigned char *font_address(void)
{
    return font_bytes;
}

__attribute__((export_name("scratch_bytes"))) int scratch_bytes(void)
{
    return sdf_scratch_bytes();
}

__attribute__((export_name("arena_peak_bytes"))) int arena_peak_bytes(void)
{
    return (int)arena_peak;
}

__attribute__((export_name("build_field"))) int build_field(int width, int height, int factor, float range)
{
    struct sdf_tile tile = { coverage_input, width, height, width, factor, range };
    return sdf_build(&tile, field_output, width / factor);
}

__attribute__((export_name("font_open"))) int font_open(void)
{
    arena_used = 0;
    return stbtt_InitFont(&font_info, font_bytes, stbtt_GetFontOffsetForIndex(font_bytes, 0));
}

__attribute__((export_name("glyph_rasterise"))) int glyph_rasterise(int codepoint, float pixel_size)
{
    float scale = stbtt_ScaleForMappingEmToPixels(&font_info, pixel_size);
    int glyph = stbtt_FindGlyphIndex(&font_info, codepoint);
    int left, top, right, bottom;
    arena_used = 0;
    stbtt_GetGlyphBitmapBox(&font_info, glyph, scale, scale, &left, &top, &right, &bottom);
    if (right <= left || bottom <= top || right - left > bitmap_side || bottom - top > bitmap_side) {
        return 0;
    }
    stbtt_MakeGlyphBitmap(&font_info, glyph_bitmap, right - left, bottom - top, bitmap_side, scale, scale, glyph);
    return (right - left) * (bottom - top);
}

__attribute__((export_name("kern_advance"))) float kern_advance(int first, int second, float pixel_size)
{
    return (float)stbtt_GetCodepointKernAdvance(&font_info, first, second) *
           stbtt_ScaleForMappingEmToPixels(&font_info, pixel_size);
}
