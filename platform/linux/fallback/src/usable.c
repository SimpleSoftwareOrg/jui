#include "platform/linux/fallback/fallback.h"

enum usable_directory { usable_count_offset = 4, usable_first_record = 12, usable_record_bytes = 16, usable_colour_tags = 4 };

static const uint32_t colour_tags[usable_colour_tags] = {0x434F4C52u, 0x43424454u, 0x73626978u, 0x53564720u};

static struct font_outline outline;

static bool coloured(const struct font_face *face) {
    uint32_t count = font_read16(face, usable_count_offset);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t tag = font_read32(face, usable_first_record + index * usable_record_bytes);
        for (uint32_t known = 0; known < usable_colour_tags; known++) {
            if (tag == colour_tags[known]) {
                return true;
            }
        }
    }
    return false;
}

bool fallback_usable(const struct font_face *face, uint32_t codepoint) {
    uint32_t glyph = font_glyph(face, codepoint);
    return glyph != 0 && !coloured(face) && font_read_outline(face, glyph, &outline);
}
