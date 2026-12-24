#include "internal.h"

#include <stddef.h>

enum {
    word_bytes = 2,
    long_bytes = 4,
    record_count_at = 2,
    records_at = 4,
    record_bytes = 8,
    platform_unicode = 0,
    platform_windows = 3,
    encoding_basic = 1,
    encoding_full = 10,
    format_segments = 4,
    format_groups = 12,
    segment_count_at = 6,
    segment_ends_at = 14,
    group_count_at = 12,
    groups_at = 16,
    group_bytes = 12,
    group_glyph_at = 8,
    known_glyph_count = 128,
    half_bits = 16,
};

struct known_glyph {
    const struct font_face *face;
    uint32_t found;
};

static struct known_glyph known_glyphs[known_glyph_count];

static const uint32_t glyph_mask = 0xFFFFu;
static const uint32_t basic_plane_end = 0xFFFFu;

static uint32_t subtable_score(const struct font_face *face, uint32_t map, uint32_t record) {
    uint32_t platform = font_read16(face, record);
    uint32_t encoding = font_read16(face, record + word_bytes);
    uint32_t format = font_read16(face, map + font_read32(face, record + long_bytes));
    if (format == format_groups && (platform == platform_unicode || (platform == platform_windows && encoding == encoding_full))) {
        return format_groups;
    }
    if (format == format_segments && (platform == platform_unicode || (platform == platform_windows && encoding == encoding_basic))) {
        return format_segments;
    }
    return 0;
}

uint32_t font_best_map(const struct font_face *face, uint32_t map) {
    uint32_t count = font_read16(face, map + record_count_at);
    uint32_t best = 0;
    uint32_t best_score = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t record = map + records_at + index * record_bytes;
        uint32_t score = subtable_score(face, map, record);
        if (score > best_score) {
            best_score = score;
            best = map + font_read32(face, record + long_bytes);
        }
    }
    return best;
}

static uint32_t find_segment(const struct font_face *face, uint32_t table, uint32_t count, uint32_t codepoint) {
    uint32_t low = 0;
    uint32_t high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / word_bytes;
        if (font_read16(face, table + segment_ends_at + middle * word_bytes) < codepoint) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low;
}

static uint32_t segment_glyph(const struct font_face *face, uint32_t table, uint32_t codepoint) {
    uint32_t count = font_read16(face, table + segment_count_at) / word_bytes;
    uint32_t segment = find_segment(face, table, count, codepoint);
    uint32_t starts = table + segment_ends_at + count * word_bytes + word_bytes;
    uint32_t deltas = starts + count * word_bytes;
    uint32_t ranges = deltas + count * word_bytes;
    uint32_t start = font_read16(face, starts + segment * word_bytes);
    if (segment >= count || codepoint < start) {
        return 0;
    }
    uint32_t delta = font_read16(face, deltas + segment * word_bytes);
    uint32_t range = font_read16(face, ranges + segment * word_bytes);
    if (range == 0) {
        return (codepoint + delta) & glyph_mask;
    }
    uint32_t glyph = font_read16(face, ranges + segment * word_bytes + range + (codepoint - start) * word_bytes);
    return glyph == 0 ? 0 : (glyph + delta) & glyph_mask;
}

static uint32_t group_glyph(const struct font_face *face, uint32_t table, uint32_t codepoint) {
    uint32_t low = 0;
    uint32_t high = font_read32(face, table + group_count_at);
    while (low < high) {
        uint32_t middle = low + (high - low) / word_bytes;
        uint32_t group = table + groups_at + middle * group_bytes;
        if (font_read32(face, group + long_bytes) < codepoint) {
            low = middle + 1;
        } else if (font_read32(face, group) > codepoint) {
            high = middle;
        } else {
            return font_read32(face, group + group_glyph_at) + (codepoint - font_read32(face, group));
        }
    }
    return 0;
}

void glyphs_forget(void) {
    for (uint32_t index = 0; index < known_glyph_count; index++) {
        known_glyphs[index].face = NULL;
    }
}

static uint32_t read_glyph(const struct font_face *face, uint32_t codepoint) {
    uint32_t table = face->character_map;
    if (table == 0) {
        return 0;
    }
    uint32_t glyph = 0;
    if (font_read16(face, table) == format_groups) {
        glyph = group_glyph(face, table, codepoint);
    } else if (codepoint <= basic_plane_end) {
        glyph = segment_glyph(face, table, codepoint);
    }
    return glyph < face->glyph_count ? glyph : 0;
}

uint32_t font_glyph(const struct font_face *face, uint32_t codepoint) {
    if (codepoint > basic_plane_end) {
        return read_glyph(face, codepoint);
    }
    struct known_glyph *known = &known_glyphs[(codepoint + face->size) % known_glyph_count];
    if (known->face != face || known->found >> half_bits != codepoint) {
        *known = (struct known_glyph){face, codepoint << half_bits | read_glyph(face, codepoint)};
    }
    return known->found & glyph_mask;
}
