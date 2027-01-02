#ifndef JUI_ICONS_INTERNAL_H
#define JUI_ICONS_INTERNAL_H

#include "icons/icons.h"

enum { icons_utf8_length = 3 };

struct icons_name {
    const char *text;
    uint32_t length;
    uint8_t utf8[icons_utf8_length];
};

struct icons_letter {
    uint8_t utf8[icons_utf8_length];
};

extern const struct icons_name icons_names[icons_count];
__attribute__((warn_unused_result)) struct icons_letter icons_spelled(uint32_t icon);

#endif
