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
    jui_font_file_count = 13
};

typedef struct {
    const uint8_t *bytes;
    uint32_t size;
} JuiFontFile;

bool jui_fonts_open(struct text_atlas *atlas, const JuiFontFile *files, uint32_t count);
struct paint_fonts jui_fonts_current(void);

#endif
