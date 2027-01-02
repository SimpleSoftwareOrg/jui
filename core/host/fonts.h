#ifndef JUI_CORE_HOST_FONTS_H
#define JUI_CORE_HOST_FONTS_H

#include <stdbool.h>
#include <stdint.h>

#include "render/paint/paint.h"

enum {
    jui_font_noto_regular = 0,
    jui_font_noto_strong = 3,
    jui_font_roboto_regular = 6,
    jui_font_roboto_strong = 9,
    jui_font_icons = 12,
    jui_font_noto_fallback = 13,
    jui_font_roboto_fallback = 14,
    jui_font_noto_fallback_more = 15,
    jui_font_roboto_fallback_more = 17,
    jui_font_fallback_more_count = 2,
    jui_font_mono = 19,
    jui_font_mono_count = 2,
    jui_font_file_count = 21
};

void jui_fonts_reset(struct text_atlas *atlas);
__attribute__((warn_unused_result)) bool jui_fonts_add(uint32_t file, const uint8_t *bytes, uint32_t size);
__attribute__((warn_unused_result)) bool jui_fonts_present(uint32_t file);
__attribute__((warn_unused_result)) struct paint_fonts jui_fonts_current(void);

#endif
