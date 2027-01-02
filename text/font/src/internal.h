#ifndef JUI_TEXT_FONT_INTERNAL_H
#define JUI_TEXT_FONT_INTERNAL_H

#include "text/font/font.h"

void kerning_forget(void);
void glyphs_forget(void);
__attribute__((warn_unused_result)) uint32_t font_table(const struct font_face *face, uint32_t tag, uint32_t least_bytes);
__attribute__((warn_unused_result)) uint32_t font_glyph_location(const struct font_face *face, uint32_t glyph);
__attribute__((warn_unused_result)) uint32_t font_best_map(const struct font_face *face, uint32_t map);

#endif
