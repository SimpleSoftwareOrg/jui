#include "msdf_glyph.h"

static struct msdf_glyph_job glyph_job;

int jui_text_run(const unsigned char *font_bytes, int codepoint, int next_codepoint, unsigned char *output)
{
    int glyph, next, kerning;
    if (msdf_glyph_open(&glyph_job, font_bytes, 32.0, 4.0)) {
        return -1;
    }
    glyph = stbtt_FindGlyphIndex(&glyph_job.font, codepoint);
    next = stbtt_FindGlyphIndex(&glyph_job.font, next_codepoint);
    kerning = stbtt_GetGlyphKernAdvance(&glyph_job.font, glyph, next);
    if (msdf_glyph_measure(&glyph_job, glyph) || !glyph_job.box.inked) {
        return -1;
    }
    if (msdf_glyph_render(&glyph_job, output, glyph_job.box.width * 3)) {
        return -1;
    }
    return glyph_job.box.advance + kerning;
}
