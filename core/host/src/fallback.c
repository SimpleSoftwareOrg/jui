#include "fallback.h"

enum {
    advance_body = 8,
    advance_caption = 7,
    line_body = 22,
    line_caption = 20,
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    space_byte = ' ',
    halves = 2
};

static uint32_t advance_of(uint32_t style) {
    return style == sdk_style_caption ? advance_caption : advance_body;
}

static uint32_t line_of(uint32_t style) {
    return style == sdk_style_caption ? line_caption : line_body;
}

static bool starts_code_point(uint8_t byte) {
    return (byte & continuation_mask) != continuation_mark;
}

static uint32_t word_width(JuiBytes text, uint32_t *offset, uint32_t advance) {
    uint32_t width = 0;
    while (*offset < text.length && text.bytes[*offset] != space_byte) {
        width += starts_code_point(text.bytes[*offset]) ? advance : 0;
        *offset += 1;
    }
    return width;
}

SdkSize fallback_text_size(JuiBytes text, uint32_t style, uint32_t max_width) {
    uint32_t advance = advance_of(style);
    uint32_t lines = 1;
    uint32_t line = 0;
    uint32_t widest = 0;
    uint32_t offset = 0;
    while (offset < text.length) {
        uint32_t gap = line > 0 ? advance : 0;
        uint32_t word = word_width(text, &offset, advance);
        bool wraps = max_width > 0 && line > 0 && line + gap + word > max_width;
        lines += wraps ? 1 : 0;
        line = wraps ? word : line + gap + word;
        widest = line > widest ? line : widest;
        offset += offset < text.length ? 1 : 0;
    }
    return sdk_size(widest, lines * line_of(style));
}

uint32_t fallback_text_offset(JuiBytes text, uint32_t style, uint32_t index) {
    uint32_t points = 0;
    for (uint32_t offset = 0; offset < text.length && points < index; offset++) {
        points += starts_code_point(text.bytes[offset]) ? 1 : 0;
    }
    return points * advance_of(style);
}

uint32_t fallback_text_index(JuiBytes text, uint32_t style, uint32_t offset) {
    uint32_t advance = advance_of(style);
    uint32_t points = 0;
    for (uint32_t byte = 0; byte < text.length; byte++) {
        points += starts_code_point(text.bytes[byte]) ? 1 : 0;
    }
    uint32_t index = (offset + advance / halves) / advance;
    return index < points ? index : points;
}
