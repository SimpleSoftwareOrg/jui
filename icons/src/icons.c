#include "icons/src/internal.h"

#include <string.h>

enum { first_letter = 0x8080EE, last_byte_shift = 16, last_byte_values = 64 };

_Static_assert(icons_count <= last_byte_values, "the icons differ in the last of their three UTF-8 bytes only");

static bool same_name(const struct icons_name *known, struct text_span name) {
    if (known->length != name.length) {
        return false;
    }
    for (uint32_t index = 0; index < name.length; index++) {
        if ((uint8_t)known->text[index] != name.bytes[index]) {
            return false;
        }
    }
    return true;
}

uint32_t icons_find(struct text_span name) {
    for (uint32_t icon = 0; icon < icons_count; icon++) {
        if (same_name(&icons_names[icon], name)) {
            return icon;
        }
    }
    return icons_fallback;
}

uint32_t icons_codepoint(uint32_t icon) {
    return icons_first_codepoint + (icon < icons_count ? icon : icons_fallback);
}

struct icons_letter icons_spelled(uint32_t icon) {
    uint32_t bytes = first_letter + ((icons_codepoint(icon) - icons_first_codepoint) << last_byte_shift);
    struct icons_letter letter;
    memcpy(letter.utf8, &bytes, sizeof letter.utf8);
    return letter;
}

uint32_t icons_draw(struct text_canvas *canvas, const struct text_font *font, struct icons_mark mark) {
    struct icons_letter letter = icons_spelled(mark.icon);
    struct text_style style = {font, mark.size, mark.colour};
    struct text_span span = {letter.utf8, sizeof letter.utf8};
    struct text_pen pen = {mark.left, mark.top + mark.size};
    return text_draw(canvas, &style, span, pen);
}
