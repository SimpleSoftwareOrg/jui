#include "core/regex/src/internal.h"
#include "rt/conv.h"

static const uint8_t class_letters[] = "dDwWsS";
static const uint8_t control_letters[] = "tnvfr";
static const uint8_t control_points[] = {0x09, 0x0A, 0x0B, 0x0C, 0x0D};
static const uint8_t syntax_letters[] = "^$\\.*+?()[]{}|/";

enum {
    hex_base = 16,
    hex_bits = 4,
    byte_digits = 2,
    unicode_digits = 4,
    table_variants = 2,
    backspace_point = 0x08
};

static void set_single(RegexItem *item, uint32_t point) {
    *item = (RegexItem){point, point, regex_form_range, 0, false};
}

static void set_table(RegexItem *item, uint32_t index) {
    *item = (RegexItem){0, 0, regex_form_table, conv_low_u8(index / table_variants), index % table_variants == 1};
}

static bool read_fixed_hex(RegexScanner *scanner, uint32_t digits, uint32_t *value) {
    uint32_t digit = 0;
    for (uint32_t i = 0; i < digits && digit != regex_none; i++) {
        digit = regex_next_hex(scanner);
        *value = (*value << hex_bits) | digit;
    }
    return digit != regex_none;
}

static bool read_braced_hex(RegexScanner *scanner, uint32_t *value) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < scanner->length && regex_peek(scanner) != regex_none && regex_peek(scanner) != '}'; i++) {
        uint32_t digit = regex_next_hex(scanner);
        if (digit == regex_none) {
            return false;
        }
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
    return read && (*value < regex_surrogate_low || *value > regex_surrogate_high);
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
    return regex_letter(syntax_letters, point) != regex_none || (in_class && point == '-');
}

static bool read_letter(uint32_t point, RegexItem *item) {
    uint32_t index = regex_letter(class_letters, point);
    if (index != regex_none) {
        set_table(item, index);
        return true;
    }
    index = regex_letter(control_letters, point);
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
        return regex_table_has(item->table, point) != item->negated;
    }
    return point >= item->low && point <= item->high;
}

RegexScanner regex_class_scanner(const RegexSpace *space, const RegexToken *token) {
    RegexScanner scanner = {space->pattern.bytes, space->pattern.length, token->value, false};
    return scanner;
}

static bool class_member(const RegexSpace *space, const RegexToken *token, uint32_t point) {
    RegexScanner scanner = regex_class_scanner(space, token);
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
        return regex_table_has(token->value, point) != ((token->flags & regex_flag_negated) != 0);
    }
    return class_member(space, token, point);
}

bool regex_both(const RegexSpace *space, uint32_t left, uint32_t right, uint32_t point) {
    if (point > regex_point_cap || (point >= regex_surrogate_low && point <= regex_surrogate_high)) {
        return false;
    }
    return regex_member(space, left, point) && regex_member(space, right, point);
}
