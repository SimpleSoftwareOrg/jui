#include "internal.h"

#include <string.h>

#include "text/breaks/breaks.h"

enum { control_limit = 0x20 };

static bool is_blank(uint32_t codepoint) {
    return codepoint == ' ' || codepoint < control_limit;
}

struct wrap_places {
    struct breaks_line breaks;
    struct text_line chance;
    struct text_line letter;
    struct text_line here;
};

bool text_breaks_softly_raw(const uint8_t *bytes, uint32_t length, uint32_t end) {
    static const uint8_t soft[] = {0xC2, walk_soft_hyphen};
    return end >= sizeof soft && end < length && memcmp(bytes + end - sizeof soft, soft, sizeof soft) == 0;
}

static void note_chance(struct wrap_places *places, const struct text_walk *walk, int32_t width) {
    struct text_line chance = places->here;
    chance.width += walk->previous == walk_soft_hyphen ? text_width(walk->style, text_hyphen) : 0;
    if (walk->previous != walk_soft_hyphen || chance.width <= width) {
        places->chance = chance;
    }
}

static void note_place(struct wrap_places *places, const struct text_walk *walk, enum breaks_kind kind, int32_t width) {
    if (kind == breaks_allowed) {
        note_chance(places, walk, width);
    } else if (breaks_cluster_boundary(walk->previous, walk->codepoint)) {
        places->letter = places->here;
    }
}

static bool takes_glyph(struct wrap_places *places, const struct text_walk *walk, int32_t width) {
    struct text_line *here = &places->here;
    int32_t right = is_blank(walk->codepoint) ? here->width : walk->pen + walk->advance;
    const struct text_line *broken = places->chance.end > here->start ? &places->chance : &places->letter;
    if (right > width && right > here->width && broken->end > here->start) {
        *here = *broken;
        return false;
    }
    here->width = right;
    return true;
}

static bool goes_on(struct wrap_places *places, const struct text_walk *walk, int32_t width) {
    enum breaks_kind kind = breaks_line_next(&places->breaks, walk->codepoint);
    note_place(places, walk, kind, width);
    return kind != breaks_mandatory && takes_glyph(places, walk, width);
}

struct text_line text_next_line(const struct text_style *style, struct text_span span, uint32_t start, int32_t width) {
    struct text_line none = {start, start, 0};
    struct wrap_places places = {.chance = none, .letter = none, .here = none};
    struct text_walk walk;
    breaks_line_reset(&places.breaks);
    walk_open(&walk, style, (struct text_span){span.bytes + start, span.length - start});
    while (walk_next(&walk)) {
        places.here.end = start + walk.start;
        if (!goes_on(&places, &walk, width)) {
            return places.here;
        }
    }
    places.here.end = span.length;
    return places.here;
}

bool text_wrap(const struct text_style *style, struct text_span span, int32_t width, struct text_lines *lines) {
    uint32_t start = 0;
    lines->count = 0;
    do {
        if (lines->count == lines->capacity) {
            return false;
        }
        lines->items[lines->count] = text_next_line(style, span, start, width);
        start = lines->items[lines->count].end;
        lines->count++;
    } while (start < span.length);
    return true;
}
