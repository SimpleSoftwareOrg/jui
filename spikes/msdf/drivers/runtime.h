#ifndef JUI_MSDF_RUNTIME_H
#define JUI_MSDF_RUNTIME_H

#include "msdf_glyph.h"

unsigned char *jui_font_buffer(void);
int jui_font_capacity(void);
int jui_font_open(void);
int jui_glyph_for(int codepoint);
int jui_glyph_render(int glyph);
const struct msdf_glyph_box *jui_glyph_box(void);
const unsigned char *jui_tile_pixels(void);
int jui_glyph_segments(void);
int jui_arena_peak(void);
int jui_scratch_bytes(void);

#endif
