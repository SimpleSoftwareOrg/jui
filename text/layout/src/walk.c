#include "internal.h"

enum {
    lead_two = 0xC0,
    lead_three = 0xE0,
    lead_four = 0xF0,
    lead_limit = 0xF5,
    tail_mask = 0x3F,
    tail_tag = 0x80,
    tail_bits = 6,
    surrogate_first = 0xD800,
    surrogate_last = 0xDFFF,
    codepoint_limit = 0x10FFFF,
    control_limit = 0x20,
    next_line = 0x85,
    line_separator = 0x2028,
    paragraph_separator = 0x2029,
    twice = 2
};

static const uint32_t shortest[] = {0, 0, 0x80, 0x800, 0x10000};
static const uint32_t lead_masks[] = {0, 0x7F, 0x1F, 0x0F, 0x07};

static uint32_t sequence_length(uint32_t lead) {
    if (lead < tail_tag) {
        return 1;
    }
    if (lead < lead_two || lead >= lead_limit) {
        return 0;
    }
    return lead < lead_three ? twice : (lead < lead_four ? twice + 1 : twice + twice);
}

uint32_t text_decode(struct text_span span, uint32_t *offset) {
    uint32_t lead = span.bytes[*offset];
    uint32_t count = sequence_length(lead);
    if (count == 0) {
        *offset += 1;
        return text_replacement;
    }
    uint32_t value = lead & lead_masks[count];
    for (uint32_t index = 1; index < count; index++) {
        uint32_t tail = span.length - *offset > index ? span.bytes[*offset + index] : 0;
        if ((tail & ~(uint32_t)tail_mask) != tail_tag) {
            *offset += index;
            return text_replacement;
        }
        value = value << tail_bits | (tail & tail_mask);
    }
    *offset += count;
    bool bad = value < shortest[count] || value > codepoint_limit || (value >= surrogate_first && value <= surrogate_last);
    return bad ? text_replacement : value;
}

int32_t walk_scale(int32_t units, int32_t size, int32_t per_em) {
    int32_t twice_product = units * size * twice + per_em;
    int32_t divisor = per_em * twice;
    int32_t quotient = twice_product / divisor;
    return twice_product % divisor < 0 ? quotient - 1 : quotient;
}

int32_t walk_size(const struct text_style *style) {
    return style->size < 0 ? 0 : (style->size > text_size_limit ? text_size_limit : style->size);
}

void walk_open(struct text_walk *walk, const struct text_style *style, struct text_span span) {
    *walk = (struct text_walk){.style = style, .span = span};
}

static bool is_invisible(uint32_t codepoint) {
    return codepoint < control_limit || codepoint == next_line || codepoint == line_separator || codepoint == paragraph_separator;
}

static void find_glyph(struct text_walk *walk) {
    const struct text_font *font = walk->style->font;
    walk->face = 0;
    walk->glyph = 0;
    for (uint32_t index = 0; index < font->count && index < text_face_capacity; index++) {
        uint32_t glyph = font_glyph(font->faces[index], walk->codepoint);
        if (glyph != 0) {
            walk->face = index;
            walk->glyph = glyph;
            return;
        }
    }
}

static int32_t units_per_em(const struct text_walk *walk) {
    return (int32_t)walk->style->font->faces[walk->face]->units_per_em;
}

static void place_glyph(struct text_walk *walk, uint32_t previous_face, uint32_t previous_glyph) {
    const struct font_face *face = walk->style->font->faces[walk->face];
    int32_t size = walk_size(walk->style);
    walk->advance = walk_scale(font_advance(face, walk->glyph), size, units_per_em(walk));
    if (walk->started && previous_face == walk->face && previous_glyph != 0 && walk->glyph != 0) {
        walk->pen += walk_scale(font_kerning(face, previous_glyph, walk->glyph), size, units_per_em(walk));
    }
}

bool walk_next(struct text_walk *walk) {
    if (walk->next >= walk->span.length || walk->style->font->count == 0) {
        return false;
    }
    uint32_t previous_face = walk->face;
    uint32_t previous_glyph = walk->glyph;
    walk->pen += walk->advance;
    walk->previous = walk->codepoint;
    walk->start = walk->next;
    walk->codepoint = text_decode(walk->span, &walk->next);
    walk->advance = 0;
    find_glyph(walk);
    if (is_invisible(walk->codepoint)) {
        walk->glyph = 0;
    } else {
        place_glyph(walk, previous_face, previous_glyph);
    }
    walk->started = true;
    return true;
}
