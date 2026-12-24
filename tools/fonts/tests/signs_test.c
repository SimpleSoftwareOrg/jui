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

/* signs.json (web_fonts.sh) takes its widths from advances.tsv: the core's own cmap reader must say the same about every sign in it,
   and have no glyph for the signs beside its ranges. */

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

#define CHUNK(name) {name, &name##_len}
#define SCRIPTS(face) {CHUNK(face##_latin), CHUNK(face##_cyrillic), CHUNK(face##_greek)}

static struct set sets[] = {
    {.family = "noto-sans", .weight = "regular", .chunks = SCRIPTS(noto_regular)},
    {.family = "noto-sans", .weight = "semibold", .chunks = SCRIPTS(noto_semibold)},
    {.family = "roboto", .weight = "regular", .chunks = SCRIPTS(roboto_regular)},
    {.family = "roboto", .weight = "medium", .chunks = SCRIPTS(roboto_medium)},
};

static bool set_opens(struct set *set) {
    bool opened = true;
    for (uint32_t index = 0; index < script_count; index++) {
        opened = opened && font_open(&set->faces[index], set->chunks[index].bytes, (uint32_t)*set->chunks[index].size);
    }
    return opened;
}

/* The advance of the sign in the face of the set that has it, -1 when none has. */
static int32_t width_of(const struct set *set, uint32_t sign) {
    for (uint32_t index = 0; index < script_count; index++) {
        uint32_t glyph = font_glyph(&set->faces[index], sign);
        if (glyph != 0) {
            return font_advance(&set->faces[index], glyph);
        }
    }
    return -1;
}

/* The next field of a line, after its tab or comma. */
static const char *after(const char *at, char separator) {
    const char *found = strchr(at, separator);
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

/* The most that kerning adds to the sign as the left one of a pair, asked of the reader for every right one. */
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

/* What the line's last column lists for the sign, as U+XXXX=units; 0 when it lists none. */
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

/* No glyph just outside a range, unless another range holds that sign. */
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
