#include "internal.h"

#include <stddef.h>

enum {
    word_bytes = 2,
    long_bytes = 4,
    halves = 2,
    lookup_list_at = 8,
    lookup_pair = 2,
    lookup_extension = 9,
    subtable_count_at = 4,
    subtables_at = 6,
    coverage_at = 2,
    first_format_at = 4,
    second_format_at = 6,
    pair_set_count_at = 8,
    pair_sets_at = 10,
    first_classes_at = 8,
    second_classes_at = 10,
    first_class_count_at = 12,
    second_class_count_at = 14,
    class_records_at = 16,
    coverage_list = 1,
    coverage_ranges = 2,
    range_bytes = 6,
    range_index_at = 4,
    classes_list = 1,
    classes_ranges = 2,
    class_list_at = 6,
    pair_by_glyph = 1,
    pair_by_class = 2,
    value_placement_bits = 3,
    value_advance_bit = 4,
    known_pair_count = 256,
    known_pair_shift = 24,
    glyph_bits = 16,
};

static const uint32_t not_found = 0xFFFFFFFFu;
static const uint32_t pair_spread = 0x9E3779B1u;

struct known_pair {
    const struct font_face *face;
    uint32_t glyphs;
    int32_t advance;
};

static struct known_pair known_pairs[known_pair_count];

struct pair_query {
    uint32_t left;
    uint32_t right;
    int32_t advance;
};

static uint32_t bit_count(uint32_t value) {
    uint32_t count = 0;
    for (uint32_t rest = value; rest != 0; rest &= rest - 1) {
        count++;
    }
    return count;
}

static uint32_t list_coverage(const struct font_face *face, uint32_t table, uint32_t glyph) {
    uint32_t low = 0;
    uint32_t high = font_read16(face, table + word_bytes);
    while (low < high) {
        uint32_t middle = low + (high - low) / halves;
        uint32_t found = font_read16(face, table + long_bytes + middle * word_bytes);
        if (found == glyph) {
            return middle;
        }
        low = found < glyph ? middle + 1 : low;
        high = found < glyph ? high : middle;
    }
    return not_found;
}

static uint32_t range_coverage(const struct font_face *face, uint32_t table, uint32_t glyph, bool indexed) {
    uint32_t low = 0;
    uint32_t high = font_read16(face, table + word_bytes);
    while (low < high) {
        uint32_t middle = low + (high - low) / halves;
        uint32_t range = table + long_bytes + middle * range_bytes;
        if (font_read16(face, range + word_bytes) < glyph) {
            low = middle + 1;
        } else if (font_read16(face, range) > glyph) {
            high = middle;
        } else {
            uint32_t value = font_read16(face, range + range_index_at);
            return indexed ? value + glyph - font_read16(face, range) : value;
        }
    }
    return not_found;
}

static uint32_t coverage_index(const struct font_face *face, uint32_t table, uint32_t glyph) {
    uint32_t format = font_read16(face, table);
    if (format == coverage_list) {
        return list_coverage(face, table, glyph);
    }
    return format == coverage_ranges ? range_coverage(face, table, glyph, true) : not_found;
}

static uint32_t glyph_class(const struct font_face *face, uint32_t table, uint32_t glyph) {
    uint32_t format = font_read16(face, table);
    if (format == classes_list) {
        uint32_t first = font_read16(face, table + word_bytes);
        uint32_t count = font_read16(face, table + long_bytes);
        return glyph >= first && glyph - first < count ? font_read16(face, table + class_list_at + (glyph - first) * word_bytes) : 0;
    }
    if (format == classes_ranges) {
        uint32_t found = range_coverage(face, table, glyph, false);
        return found == not_found ? 0 : found;
    }
    return 0;
}

static int32_t advance_of(const struct font_face *face, uint32_t record, uint32_t format) {
    if ((format & value_advance_bit) == 0) {
        return 0;
    }
    return font_signed16(face, record + bit_count(format & value_placement_bits) * word_bytes);
}

static uint32_t value_bytes(const struct font_face *face, uint32_t table) {
    return (bit_count(font_read16(face, table + first_format_at)) + bit_count(font_read16(face, table + second_format_at))) * word_bytes;
}

static bool pair_by_glyphs(const struct font_face *face, uint32_t table, uint32_t covered, struct pair_query *query) {
    uint32_t record_bytes = word_bytes + value_bytes(face, table);
    if (covered >= font_read16(face, table + pair_set_count_at)) {
        return false;
    }
    uint32_t pairs = table + font_read16(face, table + pair_sets_at + covered * word_bytes);
    uint32_t low = 0;
    for (uint32_t high = font_read16(face, pairs); low < high;) {
        uint32_t middle = low + (high - low) / halves;
        uint32_t record = pairs + word_bytes + middle * record_bytes;
        uint32_t second = font_read16(face, record);
        if (second == query->right) {
            query->advance += advance_of(face, record + word_bytes, font_read16(face, table + first_format_at));
            return true;
        }
        low = second < query->right ? middle + 1 : low;
        high = second < query->right ? high : middle;
    }
    return false;
}

static bool pair_by_classes(const struct font_face *face, uint32_t table, struct pair_query *query) {
    uint32_t first_format = font_read16(face, table + first_format_at);
    uint32_t record_bytes = value_bytes(face, table);
    uint32_t left_class = glyph_class(face, table + font_read16(face, table + first_classes_at), query->left);
    uint32_t right_class = glyph_class(face, table + font_read16(face, table + second_classes_at), query->right);
    uint32_t right_count = font_read16(face, table + second_class_count_at);
    if (left_class >= font_read16(face, table + first_class_count_at) || right_class >= right_count) {
        return true;
    }
    uint32_t record = table + class_records_at + (left_class * right_count + right_class) * record_bytes;
    query->advance += advance_of(face, record, first_format);
    return true;
}

static bool apply_subtable(const struct font_face *face, uint32_t table, struct pair_query *query) {
    uint32_t covered = coverage_index(face, table + font_read16(face, table + coverage_at), query->left);
    if (covered == not_found) {
        return false;
    }
    uint32_t format = font_read16(face, table);
    if (format == pair_by_glyph) {
        return pair_by_glyphs(face, table, covered, query);
    }
    return format == pair_by_class && pair_by_classes(face, table, query);
}

static uint32_t pair_subtable(const struct font_face *face, uint32_t lookup, uint32_t type, uint32_t index) {
    uint32_t table = lookup + font_read16(face, lookup + subtables_at + index * word_bytes);
    if (type == lookup_pair) {
        return table;
    }
    bool pair_extension = font_read16(face, table) == 1 && font_read16(face, table + word_bytes) == lookup_pair;
    return pair_extension ? table + font_read32(face, table + long_bytes) : 0;
}

static void apply_lookup(const struct font_face *face, uint32_t lookup, struct pair_query *query) {
    uint32_t type = font_read16(face, lookup);
    if (type != lookup_pair && type != lookup_extension) {
        return;
    }
    uint32_t count = font_read16(face, lookup + subtable_count_at);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t table = pair_subtable(face, lookup, type, index);
        if (table != 0 && apply_subtable(face, table, query)) {
            return;
        }
    }
}

static int32_t read_kerning(const struct font_face *face, uint32_t left, uint32_t right) {
    struct pair_query query = {left, right, 0};
    if (face->positioning == 0 || font_read16(face, face->positioning) != 1) {
        return 0;
    }
    uint32_t list = face->positioning + font_read16(face, face->positioning + lookup_list_at);
    uint32_t count = font_read16(face, list);
    for (uint32_t index = 0; index < count; index++) {
        apply_lookup(face, list + font_read16(face, list + word_bytes + index * word_bytes), &query);
    }
    return query.advance;
}

void kerning_forget(void) {
    for (uint32_t index = 0; index < known_pair_count; index++) {
        known_pairs[index].face = NULL;
    }
}

int32_t font_kerning(const struct font_face *face, uint32_t left, uint32_t right) {
    uint32_t glyphs = left << glyph_bits | right;
    struct known_pair *known = &known_pairs[(glyphs + face->size) * pair_spread >> known_pair_shift];
    if (known->face != face || known->glyphs != glyphs) {
        *known = (struct known_pair){face, glyphs, read_kerning(face, left, right)};
    }
    return known->advance;
}
