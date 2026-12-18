#include "msdf_glyph.h"

enum { font_capacity = 131072, tile_capacity = MSDF_TEXEL_CAPACITY * 3 };

static unsigned char font_bytes[font_capacity];
static unsigned char tile_pixels[tile_capacity];
static struct msdf_glyph_job glyph_job;

unsigned char *jui_font_buffer(void)
{
    return font_bytes;
}

int jui_font_capacity(void)
{
    return font_capacity;
}

int jui_font_open(void)
{
    return msdf_glyph_open(&glyph_job, font_bytes, 32.0, 4.0);
}

int jui_glyph_for(int codepoint)
{
    return stbtt_FindGlyphIndex(&glyph_job.font, codepoint);
}

int jui_glyph_render(int glyph)
{
    if (msdf_glyph_measure(&glyph_job, glyph)) {
        return -1;
    }
    if (!glyph_job.box.inked) {
        return 0;
    }
    return msdf_glyph_render(&glyph_job, tile_pixels, glyph_job.box.width * 3) ? -1 : 1;
}

const struct msdf_glyph_box *jui_glyph_box(void)
{
    return &glyph_job.box;
}

const unsigned char *jui_tile_pixels(void)
{
    return tile_pixels;
}

int jui_glyph_segments(void)
{
    return glyph_job.shape.segment_count;
}

int jui_arena_peak(void)
{
    return (int)glyph_job.arena.peak;
}

int jui_scratch_bytes(void)
{
    return (int)(sizeof glyph_job + sizeof tile_pixels);
}
