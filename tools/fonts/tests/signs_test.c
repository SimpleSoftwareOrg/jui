#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "text/font/font.h"
#include "tools/fonts/chunks/advances.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_greek.h"
#include "tools/fonts/chunks/noto_regular_latin.h"
#include "tools/fonts/chunks/noto_semibold_cyrillic.h"
#include "tools/fonts/chunks/noto_semibold_greek.h"
#include "tools/fonts/chunks/noto_semibold_latin.h"
#include "tools/fonts/chunks/roboto_medium_cyrillic.h"
#include "tools/fonts/chunks/roboto_medium_greek.h"
#include "tools/fonts/chunks/roboto_medium_latin.h"
#include "tools/fonts/chunks/roboto_regular_cyrillic.h"
#include "tools/fonts/chunks/roboto_regular_greek.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"


enum { script_count = 3, range_capacity = 64, sign_limit = 0x110000, table_limit = 131072 + 1 };

struct chunk {
    const unsigned char *bytes;
    const size_t *size;
};

struct set {
    const char *family;
    const char *weight;
    struct chunk chunks[script_count];
    struct font_face faces[script_count];
    uint32_t first[range_capacity];
    uint32_t last[range_capacity];
    uint32_t range_count;
    uint32_t checked;
};

static struct set sets[] = {
    {.family = "noto-sans", .weight = "regular", 
     .chunks = {{noto_regular_latin, &noto_regular_latin_len}, {noto_regular_cyrillic, &noto_regular_cyrillic_len}, {noto_regular_greek, &noto_regular_greek_len}}},
    {.family = "noto-sans", .weight = "semibold", 
     .chunks = {{noto_semibold_latin, &noto_semibold_latin_len}, {noto_semibold_cyrillic, &noto_semibold_cyrillic_len}, {noto_semibold_greek, &noto_semibold_greek_len}}},
    {.family = "roboto", .weight = "regular", 
     .chunks = {{roboto_regular_latin, &roboto_regular_latin_len}, {roboto_regular_cyrillic, &roboto_regular_cyrillic_len}, {roboto_regular_greek, &roboto_regular_greek_len}}},
    {.family = "roboto", .weight = "medium", 
     .chunks = {{roboto_medium_latin, &roboto_medium_latin_len}, {roboto_medium_cyrillic, &roboto_medium_cyrillic_len}, {roboto_medium_greek, &roboto_medium_greek_len}}},
};

static bool set_opens(struct set *set) {
    bool opened = true;
    for (uint32_t index = 0; index < script_count; index++) {
        opened = opened && font_open(&set->faces[index], set->chunks[index].bytes, (uint32_t)*set->chunks[index].size);
    }
    return opened;
}

static int32_t width_of(const struct set *set, uint32_t sign) {
    for (uint32_t index = 0; index < script_count; index++) {
        uint32_t glyph = font_glyph(&set->faces[index], sign);
        if (glyph != 0) {
            return font_advance(&set->faces[index], glyph);
        }
    }
    return -1;
}

static const char *after(const char *cursor, char separator) {
    const char *found = strchr(cursor, separator);
    return found ? found + 1 : "";
}

static struct set *set_of(const char *line) {
    const char *weight = after(line, '\t');
    for (size_t index = 0; index < sizeof sets / sizeof sets[0]; index++) {
        struct set *set = &sets[index];
        if (strncmp(line, set->family, strlen(set->family)) == 0 && line[strlen(set->family)] == '\t' &&
            strncmp(weight, set->weight, strlen(set->weight)) == 0) {
            return set;
        }
    }
    return NULL;
}

static int32_t widest_of(const struct set *set, uint32_t sign) {
    int32_t most = 0;
    for (uint32_t index = 0; index < script_count; index++) {
        uint32_t left = font_glyph(&set->faces[index], sign);
        for (uint32_t right = 0; left != 0 && right < set->faces[index].glyph_count; right++) {
            int32_t added = font_kerning(&set->faces[index], left, right);
            most = added > most ? added : most;
        }
    }
    return most;
}

static int32_t listed_kerning(const char *column, uint32_t sign) {
    for (const char *entry = column; entry[0] == 'U'; entry = after(entry, ',')) {
        if (strtoul(entry + 2, NULL, 16) == sign) {
            return (int32_t)strtoul(after(entry, '='), NULL, 10);
        }
        if (strcspn(entry, ",\n") == strcspn(entry, "\n")) {
            break;
        }
    }
    return 0;
}

static void line_holds(ctest_t *test, struct set *set, const char *line) {
    const char *first = after(after(after(line, '\t'), '\t'), '\t');
    uint32_t start = (uint32_t)strtoul(first + 2, NULL, 16);
    uint32_t end = (uint32_t)strtoul(after(first, '\t') + 2, NULL, 16);
    const char *width = after(after(first, '\t'), '\t');
    const char *kerned = after(width, '\t');
    for (uint32_t sign = start; sign <= end; sign++) {
        CHECK_EQ_U64(test, (uint64_t)width_of(set, sign), strtoul(width, NULL, 10));
        CHECK_EQ_U64(test, (uint64_t)widest_of(set, sign), (uint64_t)listed_kerning(kerned, sign));
        width = after(width, ',');
        set->checked++;
    }
    set->first[set->range_count] = start;
    set->last[set->range_count] = end;
    set->range_count++;
}

static bool listed(const struct set *set, uint32_t sign) {
    bool found = false;
    for (uint32_t index = 0; index < set->range_count; index++) {
        found = found || (sign >= set->first[index] && sign <= set->last[index]);
    }
    return found;
}

static void edges_are_empty(ctest_t *test, const struct set *set) {
    for (uint32_t index = 0; index < set->range_count; index++) {
        uint32_t outside[] = {set->first[index] - 1, set->last[index] + 1};
        for (uint32_t side = 0; side < 2; side++) {
            if (outside[side] < sign_limit && !listed(set, outside[side])) {
                CHECK_EQ_U64(test, (uint64_t)width_of(set, outside[side]), (uint64_t)-1);
            }
        }
    }
}

static void the_table_says_what_the_cmap_says(ctest_t *test) {
    for (size_t index = 0; index < sizeof sets / sizeof sets[0]; index++) {
        CHECK(test, set_opens(&sets[index]));
    }
    static char table[table_limit];
    CHECK(test, advances_len < table_limit);
    memcpy(table, advances, advances_len < table_limit ? advances_len : 0);
    for (const char *line = after(table, '\n'); *line != '\0'; line = after(line, '\n')) {
        struct set *set = set_of(line);
        if (set != NULL && set->range_count < range_capacity) {
            line_holds(test, set, line);
        }
    }
    for (size_t index = 0; index < sizeof sets / sizeof sets[0]; index++) {
        CHECK(test, sets[index].checked > 0 && sets[index].range_count < range_capacity);
        edges_are_empty(test, &sets[index]);
    }
}

CTEST_SUITE("signs",
            { "the_table_says_what_the_cmap_says", the_table_says_what_the_cmap_says })
