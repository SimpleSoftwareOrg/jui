#include "internal.h"

#include "text/breaks/breaks.h"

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
    twice = 2,
    sign_parts = 4,
    range_shift = 8,
    range_mask = 0xFF
};

static const uint32_t spaces[] = {0x000901, 0x168001, 0x20000B, 0x202F01, 0x205F01, 0x300001};
static const uint32_t widthless[] = {0x034F01, 0x061C01, 0x180B05, 0x200B05, 0x202A05, 0x206010, 0xFE0010, 0xFEFF01, 0xE000080, 0xE0100F0};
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

uint32_t text_decode_raw(const uint8_t *bytes, uint32_t length, uint32_t *offset) {
    uint32_t lead = bytes[*offset];
    uint32_t count = sequence_length(lead);
    if (count == 0) {
        *offset += 1;
        return text_replacement;
    }
    uint32_t value = lead & lead_masks[count];
    for (uint32_t index = 1; index < count; index++) {
        uint32_t tail = length - *offset > index ? bytes[*offset + index] : 0;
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

int32_t walk_sign_side(int32_t size) {
    return size + size / sign_parts;
}

void walk_open(struct text_walk *walk, const struct text_style *style, struct text_span span) {
    *walk = (struct text_walk){.style = style, .span = span};
}

static bool is_invisible(uint32_t codepoint) {
    bool control = codepoint < control_limit && codepoint != '\t';
    return control || codepoint == walk_soft_hyphen || codepoint == next_line || codepoint == line_separator || codepoint == paragraph_separator;
}

static bool within(const uint32_t *ranges, uint32_t count, uint32_t codepoint) {
    bool found = false;
    for (uint32_t index = 0; index < count; index++) {
        found = found || codepoint - (ranges[index] >> range_shift) < (ranges[index] & range_mask);
    }
    return found;
}

static bool is_space(uint32_t codepoint) {
    return within(spaces, sizeof spaces / sizeof spaces[0], codepoint);
}

static bool is_widthless(uint32_t codepoint) {
    return within(widthless, sizeof widthless / sizeof widthless[0], codepoint);
}

static bool find_glyph(struct text_walk *walk, uint32_t codepoint) {
    const struct text_font *font = walk->style->font;
    for (walk->face = 0; walk->face < font->count && walk->face < text_face_capacity; walk->face++) {
        walk->glyph = font_glyph(font->faces[walk->face], codepoint);
        if (walk->glyph != 0) {
            return true;
        }
    }
    walk->face = 0;
    return false;
}

static uint32_t instead(struct text_walk *walk) {
    if (is_space(walk->codepoint)) {
        return ' ';
    }
    bool mark = walk->started && !breaks_cluster_boundary(walk->previous, walk->codepoint);
    bool part = is_widthless(walk->codepoint) || (mark && walk->replaced);
    walk->unknown = !part;
    return part || mark ? 0 : text_replacement;
}

static void take_cluster(struct text_walk *walk) {
    struct breaks_cluster cluster = {.started = false};
    uint32_t next = walk->next;
    bool begun = breaks_cluster_next(&cluster, walk->codepoint);
    while (begun && next < walk->span.length && !breaks_cluster_next(&cluster, text_decode(walk->span, &next))) {
        walk->next = next;
    }
}

static void take_sign(struct text_walk *walk) {
    take_cluster(walk);
    walk->advance = walk_sign_side(walk_size(walk->style));
    walk->face = text_face_capacity;
    walk->glyph = walk_sign;
    walk->replaced = false;
}

static bool find_sign(struct text_walk *walk) {
    uint32_t wanted = walk->codepoint;
    for (uint32_t tries = 0; tries < twice && wanted != 0; tries++) {
        if (find_glyph(walk, wanted)) {
            walk->replaced = wanted == text_replacement;
            return true;
        }
        if (breaks_pictured(wanted)) {
            take_sign(walk);
            return false;
        }
        wanted = instead(walk);
    }
    return false;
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
    walk->glyph = 0;
    walk->unknown = false;
    if (!is_invisible(walk->codepoint) && find_sign(walk)) {
        place_glyph(walk, previous_face, previous_glyph);
    }
    walk->started = true;
    return true;
}
