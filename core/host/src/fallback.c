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

static uint32_t count_points(JuiBytes text) {
    uint32_t points = 0;
    for (uint32_t byte = 0; byte < text.length; byte++) {
        points += starts_code_point(text.bytes[byte]) ? 1 : 0;
    }
    return points;
}

uint32_t fallback_text_index(JuiBytes text, uint32_t style, uint32_t offset) {
    uint32_t advance = advance_of(style);
    uint32_t points = count_points(text);
    uint32_t index = (offset + advance / halves) / advance;
    return index < points ? index : points;
}

typedef struct {
    JuiBytes text;
    uint32_t advance;
    uint32_t max_width;
    uint32_t offset;
    uint32_t points;
    uint32_t line;
    uint32_t across;
} Walk;

static Walk walk_of(JuiBytes text, uint32_t style, uint32_t max_width) {
    Walk walk = {text, advance_of(style), max_width, 0, 0, 0, 0};
    return walk;
}

static void wrap_word(Walk *walk) {
    bool word_start = walk->offset == 0 || walk->text.bytes[walk->offset - 1] == space_byte;
    if (!word_start || walk->text.bytes[walk->offset] == space_byte) {
        return;
    }
    uint32_t probe = walk->offset;
    uint32_t word = word_width(walk->text, &probe, walk->advance);
    if (walk->max_width > 0 && walk->across > 0 && walk->across + word > walk->max_width) {
        walk->line++;
        walk->across = 0;
    }
}

static void walk_to(Walk *walk, uint32_t index) {
    while (walk->offset < walk->text.length) {
        if (starts_code_point(walk->text.bytes[walk->offset])) {
            wrap_word(walk);
            if (walk->points == index) {
                return;
            }
            walk->points++;
            walk->across += walk->advance;
        }
        walk->offset++;
    }
}

uint32_t fallback_text_point(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t index) {
    Walk walk = walk_of(text, style, max_width);
    walk_to(&walk, index);
    return sdk_point(walk.across, walk.line * line_of(style));
}

uint32_t fallback_text_hit(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t point) {
    uint32_t line = sdk_top(point) / line_of(style);
    uint32_t across = sdk_left(point) + advance_of(style) / halves;
    Walk walk = walk_of(text, style, max_width);
    uint32_t found = 0;
    uint32_t points = count_points(text);
    for (uint32_t index = 0; index <= points; index++) {
        walk_to(&walk, index);
        bool before = walk.line < line || (walk.line == line && walk.across <= across);
        found = before ? index : found;
    }
    return found;
}
