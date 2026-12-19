#ifndef JUI_TOOLS_LOOKS_CONTRAST_H
#define JUI_TOOLS_LOOKS_CONTRAST_H

#include <stdbool.h>
#include <stdint.h>

#include "render/render.h"

enum {
    looks_text_tenths = 45,
    looks_large_tenths = 30,
    looks_focus_tenths = 30,
    looks_tenths = 10
};

typedef struct {
    double red;
    double green;
    double blue;
} LooksShade;

void looks_open(void);
uint32_t looks_ratio_tenths(LooksShade one, LooksShade other);
LooksShade looks_over(struct render_colour colour, LooksShade under);
bool looks_large(uint32_t style);
uint32_t looks_wanted_tenths(uint32_t style);
struct render_colour looks_ink(uint32_t style);

#endif
