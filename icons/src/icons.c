#include "icons/src/internal.h"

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

uint32_t icons_draw(struct text_canvas *canvas, const struct text_font *font, struct icons_mark mark) {
    const struct icons_name *known = &icons_names[mark.icon < icons_count ? mark.icon : icons_fallback];
    struct text_style style = {font, mark.size, mark.colour};
    struct text_span span = {known->utf8, icons_utf8_length};
    struct text_pen pen = {mark.left, mark.top + mark.size};
    return text_draw(canvas, &style, span, pen);
}
