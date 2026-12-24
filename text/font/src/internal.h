#ifndef JUI_TEXT_FONT_INTERNAL_H
#define JUI_TEXT_FONT_INTERNAL_H

#include "text/font/font.h"

void kerning_forget(void);
void glyphs_forget(void);
uint32_t font_best_map(const struct font_face *face, uint32_t map);

#endif
