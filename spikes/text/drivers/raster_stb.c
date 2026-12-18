#include "arena.h"
#include "atlas.h"
#include "driver.h"
#include "sample.h"
#include "stb_truetype.h"

struct stb_run {
    stbtt_fontinfo font;
    struct jui_atlas atlas;
    float scale;
    int pen_x;
    int previous_glyph;
};

static void rasterise_glyph(struct stb_run *run, int glyph)
{
    int left, top, right, bottom;
    unsigned char *target;
    stbtt_GetGlyphBitmapBox(&run->font, glyph, run->scale, run->scale, &left, &top, &right, &bottom);
    if (right <= left || bottom <= top) {
        return;
    }
    if (!jui_atlas_place(&run->atlas, (unsigned)glyph, right - left, bottom - top, &target)) {
        return;
    }
    stbtt_MakeGlyphBitmap(&run->font, target, right - left, bottom - top, jui_atlas_side, run->scale, run->scale,
                          glyph);
}

static void advance_pen(struct stb_run *run, int glyph)
{
    int advance, bearing;
    stbtt_GetGlyphHMetrics(&run->font, glyph, &advance, &bearing);
    if (run->previous_glyph) {
        advance += stbtt_GetGlyphKernAdvance(&run->font, run->previous_glyph, glyph);
    }
    run->pen_x += (int)((float)advance * run->scale);
    run->previous_glyph = glyph;
}

static void place_codepoint(struct stb_run *run, unsigned codepoint)
{
    int glyph = stbtt_FindGlyphIndex(&run->font, (int)codepoint);
    if (!jui_atlas_contains(&run->atlas, (unsigned)glyph)) {
        rasterise_glyph(run, glyph);
    }
    advance_pen(run, glyph);
}

int jui_text_run(const unsigned char *font_data, int font_size, int pixel_height, unsigned char *atlas_pixels,
                 unsigned char *arena_memory, int arena_size)
{
    struct stb_run run;
    int offset = 0;
    unsigned codepoint;
    (void)font_size;
    jui_arena_reset(arena_memory, (size_t)arena_size);
    if (!stbtt_InitFont(&run.font, font_data, stbtt_GetFontOffsetForIndex(font_data, 0))) {
        return -1;
    }
    run.scale = stbtt_ScaleForMappingEmToPixels(&run.font, (float)pixel_height);
    run.pen_x = 0;
    run.previous_glyph = 0;
    jui_atlas_start(&run.atlas, atlas_pixels);
    jui_arena_mark_setup();
    while (offset < jui_sample_length) {
        offset += jui_utf8_decode(jui_sample_text, jui_sample_length, offset, &codepoint);
        place_codepoint(&run, codepoint);
    }
    return run.pen_x * 1000 + run.atlas.glyph_count;
}
