#include "core/regex/src/internal.h"

static const RegexRange ranges[] = {
    {0x30, 0x39},
    {0x30, 0x39}, {0x41, 0x5A}, {0x5F, 0x5F}, {0x61, 0x7A},
    {0x09, 0x0D}, {0x20, 0x20}, {0xA0, 0xA0}, {0x1680, 0x1680}, {0x2000, 0x200A},
    {0x2028, 0x2029}, {0x202F, 0x202F}, {0x205F, 0x205F}, {0x3000, 0x3000}, {0xFEFF, 0xFEFF},
    {0x0A, 0x0A}, {0x0D, 0x0D}, {0x2028, 0x2029},
};

static const uint8_t table_starts[] = {0, 1, 5, 15, 18};

const RegexRange *regex_table_ranges(uint32_t table, uint32_t *count) {
    *count = (uint32_t)(table_starts[table + 1] - table_starts[table]);
    return ranges + table_starts[table];
}

bool regex_table_has(uint32_t table, uint32_t point) {
    uint32_t count = 0;
    const RegexRange *table_ranges = regex_table_ranges(table, &count);
    for (uint32_t i = 0; i < count; i++) {
        if (point >= table_ranges[i].low && point <= table_ranges[i].high) {
            return true;
        }
    }
    return false;
}

__attribute__((minsize)) bool regex_word(uint32_t point) {
    return regex_table_has(regex_table_word, point);
}
