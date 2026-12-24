#include <string.h>

#include "ctest/ctest.h"
#include "text/font/font.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum {
    first_record = 12,
    record_bytes = 16,
    offset_field = 8,
    length_field = 12,
    count_field = 5,
    long_bytes = 4,
    byte_bits = 8,
    font_bytes = 65536,
};

struct needed_table {
    const char *tag;
    uint32_t least;
    bool needed;
};

static const struct needed_table tables[] = {
    {"head", 54, true}, {"hhea", 36, true}, {"maxp", 6, true}, {"cmap", 4, true},
    {"glyf", 0, true},  {"loca", 0, true},  {"hmtx", 4, true}, {"GPOS", 8, false},
};

static uint8_t bytes[font_bytes];
static struct font_face face;

static uint32_t record_of(const char *tag) {
    for (uint32_t i = 0; i < bytes[count_field]; i++) {
        uint32_t record = first_record + i * record_bytes;
        if (memcmp(bytes + record, tag, long_bytes) == 0) {
            return record;
        }
    }
    return 0;
}

static uint32_t fresh(ctest_t *test, const char *tag) {
    CHECK(test, roboto_regular_latin_len <= sizeof bytes);
    memcpy(bytes, roboto_regular_latin, roboto_regular_latin_len);
    CHECK(test, font_open(&face, bytes, (uint32_t)roboto_regular_latin_len) && face.positioning != 0);
    uint32_t record = record_of(tag);
    CHECK(test, record != 0);
    return record;
}

static void put(uint32_t offset, uint32_t value) {
    for (uint32_t i = 0; i < long_bytes; i++) {
        bytes[offset + i] = (uint8_t)(value >> (byte_bits * (long_bytes - 1 - i)));
    }
}

static bool refused(const struct needed_table *table) {
    bool opened = font_open(&face, bytes, (uint32_t)roboto_regular_latin_len);
    return table->needed ? !opened : opened && face.positioning == 0;
}

static void a_font_without_one_of_its_tables(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof tables / sizeof tables[0]; i++) {
        bytes[fresh(test, tables[i].tag)] = '?';
        CHECK(test, refused(&tables[i]));
    }
}

static void a_table_that_starts_or_ends_past_the_file(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof tables / sizeof tables[0]; i++) {
        put(fresh(test, tables[i].tag) + offset_field, (uint32_t)roboto_regular_latin_len + 1);
        CHECK(test, refused(&tables[i]));
        put(fresh(test, tables[i].tag) + offset_field, UINT32_MAX);
        CHECK(test, refused(&tables[i]));
        put(fresh(test, tables[i].tag) + length_field, UINT32_MAX);
        CHECK(test, refused(&tables[i]));
    }
}

static void a_table_too_short_for_what_is_read_from_it(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof tables / sizeof tables[0]; i++) {
        uint32_t length = fresh(test, tables[i].tag) + length_field;
        put(length, tables[i].least);
        CHECK(test, !refused(&tables[i]));
        put(length, tables[i].least - 1);
        CHECK(test, refused(&tables[i]));
    }
}

CTEST_SUITE("font_open", {"a_font_without_one_of_its_tables", a_font_without_one_of_its_tables},
            {"a_table_that_starts_or_ends_past_the_file", a_table_that_starts_or_ends_past_the_file},
            {"a_table_too_short_for_what_is_read_from_it", a_table_too_short_for_what_is_read_from_it})
