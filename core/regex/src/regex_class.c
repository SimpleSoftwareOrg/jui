#include "core/regex/src/internal.h"

typedef struct {
    uint32_t low;
    uint32_t high;
} RegexRange;

typedef struct {
    const RegexRange *ranges;
    uint32_t count;
} RegexTableView;

static const RegexRange digit_ranges[] = {{0x30, 0x39}};
static const RegexRange word_ranges[] = {{0x30, 0x39}, {0x41, 0x5A}, {0x5F, 0x5F}, {0x61, 0x7A}};
static const RegexRange space_ranges[] = {{0x09, 0x0D},     {0x20, 0x20},     {0xA0, 0xA0},     {0x1680, 0x1680},
                                          {0x2000, 0x200A}, {0x2028, 0x2029}, {0x202F, 0x202F}, {0x205F, 0x205F},
                                          {0x3000, 0x3000}, {0xFEFF, 0xFEFF}};
static const RegexRange line_ranges[] = {{0x0A, 0x0A}, {0x0D, 0x0D}, {0x2028, 0x2029}};
static const RegexTableView tables[] = {{digit_ranges, 1}, {word_ranges, 4}, {space_ranges, 10}, {line_ranges, 3}};

static const uint8_t class_letters[] = "dDwWsS";
static const uint8_t control_letters[] = "tnvfr";
static const uint8_t control_points[] = {0x09, 0x0A, 0x0B, 0x0C, 0x0D};
static const uint8_t syntax_letters[] = "^$\\.*+?()[]{}|/";

enum {
    surrogate_low = 0xD800,
    surrogate_high = 0xDFFF,
    surrogate_after = 0xE000,
    hex_base = 16,
    hex_bits = 4,
    hex_letter = 10,
    byte_digits = 2,
    unicode_digits = 4,
    table_variants = 2,
    backspace_point = 0x08
};

static uint32_t find_letter(const uint8_t *letters, uint32_t point) {
    for (uint32_t i = 0; letters[i] != 0; i++) {
        if (letters[i] == point) {
            return i;
        }
    }
    return regex_none;
}

static bool table_member(uint32_t table, uint32_t point) {
    const RegexTableView *view = &tables[table];
    for (uint32_t i = 0; i < view->count; i++) {
        if (point >= view->ranges[i].low && point <= view->ranges[i].high) {
            return true;
        }
    }
    return false;
}

bool regex_word(uint32_t point) {
    return table_member(regex_table_word, point);
}

static void set_single(RegexItem *item, uint32_t point) {
    *item = (RegexItem){point, point, regex_form_range, 0, false};
}

static void set_table(RegexItem *item, uint32_t index) {
    *item = (RegexItem){0, 0, regex_form_table, (index / table_variants) & regex_byte_mask, index % table_variants == 1};
}

static uint32_t hex_value(uint32_t point) {
    if (point >= '0' && point <= '9') {
        return point - '0';
    }
    if (point >= 'A' && point <= 'F') {
        return point - 'A' + hex_letter;
    }
    if (point >= 'a' && point <= 'f') {
        return point - 'a' + hex_letter;
    }
    return regex_none;
}

static bool read_fixed_hex(RegexScanner *scanner, uint32_t digits, uint32_t *value) {
    for (uint32_t i = 0; i < digits; i++) {
        uint32_t digit = hex_value(regex_peek(scanner));
        if (digit == regex_none) {
            return false;
        }
        regex_skip(scanner);
        *value = (*value << hex_bits) | digit;
    }
    return true;
}

static bool read_braced_hex(RegexScanner *scanner, uint32_t *value) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < scanner->length && regex_peek(scanner) != regex_none && regex_peek(scanner) != '}'; i++) {
        uint32_t digit = hex_value(regex_peek(scanner));
        if (digit == regex_none) {
            return false;
        }
        regex_skip(scanner);
        *value = *value * hex_base + digit;
        count++;
        if (*value > regex_point_cap) {
            return false;
        }
    }
    return count > 0 && regex_eat(scanner, '}');
}

static bool read_unicode(RegexScanner *scanner, uint32_t *value) {
    bool read = regex_eat(scanner, '{') ? read_braced_hex(scanner, value) : read_fixed_hex(scanner, unicode_digits, value);
    return read && (*value < surrogate_low || *value > surrogate_high);
}

static bool read_numeric(RegexScanner *scanner, uint32_t point, RegexItem *item) {
    uint32_t value = 0;
    bool read = false;
    if (point == '0') {
        uint32_t after = regex_peek(scanner);
        read = after < '0' || after > '9';
    } else if (point == 'x') {
        read = read_fixed_hex(scanner, byte_digits, &value);
    } else if (point == 'u') {
        read = read_unicode(scanner, &value);
    }
    set_single(item, value);
    return read;
}

static bool read_boundary(uint32_t point, bool in_class, RegexItem *item) {
    if (in_class) {
        set_single(item, backspace_point);
        return point == 'b';
    }
    *item = (RegexItem){point == 'b' ? regex_anchor_boundary : regex_anchor_inside, 0, regex_form_anchor, 0, false};
    return true;
}

static bool literal_escape(uint32_t point, bool in_class) {
    return find_letter(syntax_letters, point) != regex_none || (in_class && point == '-');
}

static bool read_letter(uint32_t point, RegexItem *item) {
    uint32_t index = find_letter(class_letters, point);
    if (index != regex_none) {
        set_table(item, index);
        return true;
    }
    index = find_letter(control_letters, point);
    if (index != regex_none) {
        set_single(item, control_points[index]);
        return true;
    }
    return false;
}

bool regex_read_escape(RegexScanner *scanner, bool in_class, RegexItem *item) {
    uint32_t point = regex_next(scanner);
    if (point == 'b' || point == 'B') {
        return read_boundary(point, in_class, item);
    }
    if (read_letter(point, item)) {
        return true;
    }
    if ((point >= '0' && point <= '9') || point == 'x' || point == 'u') {
        return read_numeric(scanner, point, item);
    }
    set_single(item, point);
    return literal_escape(point, in_class);
}

static bool read_atom(RegexScanner *scanner, RegexItem *item) {
    uint32_t point = regex_peek(scanner);
    if (point == '\\') {
        regex_skip(scanner);
        return regex_read_escape(scanner, true, item);
    }
    if (point == '[' || (point == '&' && regex_peek_second(scanner) == '&')) {
        return false;
    }
    set_single(item, regex_next(scanner));
    return !scanner->failed;
}

bool regex_read_item(RegexScanner *scanner, RegexItem *item) {
    if (!read_atom(scanner, item)) {
        return false;
    }
    if (regex_peek(scanner) != '-' || regex_peek_second(scanner) == ']') {
        return true;
    }
    regex_skip(scanner);
    RegexItem last;
    if (regex_peek(scanner) == '-' || !read_atom(scanner, &last)) {
        return false;
    }
    if (item->form != regex_form_range || last.form != regex_form_range || item->low > last.low) {
        return false;
    }
    item->high = last.low;
    return true;
}

static bool item_member(const RegexItem *item, uint32_t point) {
    if (item->form == regex_form_table) {
        return table_member(item->table, point) != item->negated;
    }
    return point >= item->low && point <= item->high;
}

static RegexScanner class_scanner(const RegexSpace *space, const RegexToken *token) {
    RegexScanner scanner = {space->pattern.bytes, space->pattern.length, token->value, false};
    return scanner;
}

static bool class_member(const RegexSpace *space, const RegexToken *token, uint32_t point) {
    RegexScanner scanner = class_scanner(space, token);
    bool hit = false;
    for (uint32_t i = 0; i < regex_pattern_cap && !hit && regex_peek(&scanner) != ']'; i++) {
        RegexItem item;
        if (!regex_read_item(&scanner, &item)) {
            break;
        }
        hit = item_member(&item, point);
    }
    return hit != ((token->flags & regex_flag_negated) != 0);
}

bool regex_member(const RegexSpace *space, uint32_t index, uint32_t point) {
    const RegexToken *token = &space->tokens[index];
    if (token->kind == regex_kind_point) {
        return token->value == point;
    }
    if (token->kind == regex_kind_escape) {
        return table_member(token->value, point) != ((token->flags & regex_flag_negated) != 0);
    }
    return class_member(space, token, point);
}

static bool meet_at(const RegexSpace *space, uint32_t left, uint32_t right, uint32_t point) {
    if (point > regex_point_cap || (point >= surrogate_low && point <= surrogate_high)) {
        return false;
    }
    return regex_member(space, left, point) && regex_member(space, right, point);
}

static bool meet_table(const RegexSpace *space, uint32_t left, uint32_t right, uint32_t table) {
    const RegexTableView *view = &tables[table];
    for (uint32_t i = 0; i < view->count; i++) {
        if (meet_at(space, left, right, view->ranges[i].low) || meet_at(space, left, right, view->ranges[i].high + 1)) {
            return true;
        }
    }
    return false;
}

static bool meet_item(const RegexSpace *space, uint32_t left, uint32_t right, const RegexItem *item) {
    if (item->form == regex_form_table) {
        return meet_table(space, left, right, item->table);
    }
    return meet_at(space, left, right, item->low) || meet_at(space, left, right, item->high + 1);
}

static bool meet_class(const RegexSpace *space, uint32_t source, uint32_t left, uint32_t right) {
    RegexScanner scanner = class_scanner(space, &space->tokens[source]);
    for (uint32_t i = 0; i < regex_pattern_cap && regex_peek(&scanner) != ']'; i++) {
        RegexItem item;
        if (!regex_read_item(&scanner, &item)) {
            return false;
        }
        if (meet_item(space, left, right, &item)) {
            return true;
        }
    }
    return false;
}

static bool meet_token(const RegexSpace *space, uint32_t source, uint32_t left, uint32_t right) {
    const RegexToken *token = &space->tokens[source];
    if (token->kind == regex_kind_point) {
        return meet_at(space, left, right, token->value) || meet_at(space, left, right, token->value + 1);
    }
    if (token->kind == regex_kind_escape) {
        return meet_table(space, left, right, token->value);
    }
    return meet_class(space, source, left, right);
}

bool regex_meet(const RegexSpace *space, uint32_t left, uint32_t right) {
    if (meet_at(space, left, right, 0) || meet_at(space, left, right, surrogate_after)) {
        return true;
    }
    return meet_token(space, left, left, right) || meet_token(space, right, left, right);
}
