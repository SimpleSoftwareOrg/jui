#include "core/regex/src/internal.h"

static const RegexRange digit_ranges[] = {{0x30, 0x39}};
static const RegexRange word_ranges[] = {{0x30, 0x39}, {0x41, 0x5A}, {0x5F, 0x5F}, {0x61, 0x7A}};
static const RegexRange space_ranges[] = {{0x09, 0x0D},     {0x20, 0x20},     {0xA0, 0xA0},     {0x1680, 0x1680},
                                          {0x2000, 0x200A}, {0x2028, 0x2029}, {0x202F, 0x202F}, {0x205F, 0x205F},
                                          {0x3000, 0x3000}, {0xFEFF, 0xFEFF}};
static const RegexRange line_ranges[] = {{0x0A, 0x0A}, {0x0D, 0x0D}, {0x2028, 0x2029}};
static const RegexTableView tables[] = {{digit_ranges, 1}, {word_ranges, 4}, {space_ranges, 10}, {line_ranges, 3}};

const RegexTableView *regex_table_view(uint32_t table) {
    return &tables[table];
}

bool regex_table_has(uint32_t table, uint32_t point) {
    const RegexTableView *view = &tables[table];
    for (uint32_t i = 0; i < view->count; i++) {
        if (point >= view->ranges[i].low && point <= view->ranges[i].high) {
            return true;
        }
    }
    return false;
}

bool regex_word(uint32_t point) {
    return regex_table_has(regex_table_word, point);
}
