#include "core/regex/src/internal.h"

typedef struct {
    RegexSpace *space;
    RegexScanner scanner;
} RegexParser;

static const uint8_t forbidden_letters[] = "{}]*+?";
static const uint8_t quantifier_letters[] = "*+?{";

enum {
    decimal_base = 10
};

static bool listed(const uint8_t *letters, uint32_t point) {
    for (uint32_t i = 0; letters[i] != 0; i++) {
        if (letters[i] == point) {
            return true;
        }
    }
    return false;
}

static void fail(RegexParser *parser) {
    parser->scanner.failed = true;
}

static void add_token(RegexParser *parser, uint32_t kind, uint32_t value, uint32_t flags) {
    RegexSpace *space = parser->space;
    if (space->count >= regex_token_cap) {
        fail(parser);
        return;
    }
    space->tokens[space->count] = (RegexToken){value, regex_unlinked, 0, 0, kind & regex_byte_mask, flags & regex_byte_mask};
    space->count++;
}

static bool read_decimal(RegexScanner *scanner, uint32_t *value) {
    uint32_t point = regex_peek(scanner);
    if (point < '0' || point > '9') {
        return false;
    }
    for (uint32_t i = 0; i < scanner->length && point >= '0' && point <= '9'; i++) {
        regex_skip(scanner);
        *value = *value * decimal_base + (point - '0');
        *value = *value > regex_bound_cap ? regex_bound_cap + 1 : *value;
        point = regex_peek(scanner);
    }
    return true;
}

static void set_bounds(RegexToken *token, uint32_t minimum, uint32_t maximum, bool unbounded) {
    uint32_t flags = token->flags | regex_flag_quantified | (unbounded ? regex_flag_unbounded : 0u);
    token->flags = flags & regex_byte_mask;
    token->minimum = minimum & regex_half_mask;
    token->maximum = maximum & regex_half_mask;
}

static void read_braces(RegexParser *parser, RegexToken *token) {
    RegexScanner *scanner = &parser->scanner;
    uint32_t minimum = 0;
    uint32_t maximum = 0;
    if (!read_decimal(scanner, &minimum) || minimum > regex_bound_cap) {
        fail(parser);
    } else if (regex_eat(scanner, '}')) {
        set_bounds(token, minimum, minimum, false);
    } else if (!regex_eat(scanner, ',')) {
        fail(parser);
    } else if (regex_eat(scanner, '}')) {
        set_bounds(token, minimum, 0, true);
    } else if (!read_decimal(scanner, &maximum) || !regex_eat(scanner, '}') || maximum > regex_bound_cap || maximum < minimum) {
        fail(parser);
    } else {
        set_bounds(token, minimum, maximum, false);
    }
}

static void read_bounds(RegexParser *parser, RegexToken *token) {
    uint32_t point = regex_next(&parser->scanner);
    if (point == '*') {
        set_bounds(token, 0, 0, true);
    } else if (point == '+') {
        set_bounds(token, 1, 0, true);
    } else if (point == '?') {
        set_bounds(token, 0, 1, false);
    } else {
        read_braces(parser, token);
    }
}

static void quantifier(RegexParser *parser, uint32_t head) {
    RegexScanner *scanner = &parser->scanner;
    if (!listed(quantifier_letters, regex_peek(scanner))) {
        return;
    }
    RegexToken *token = &parser->space->tokens[head];
    if (token->kind == regex_kind_anchor || regex_lookahead(token)) {
        fail(parser);
        return;
    }
    read_bounds(parser, token);
    if (regex_peek(scanner) == '?') {
        regex_skip(scanner);
    }
    if (listed(quantifier_letters, regex_peek(scanner))) {
        fail(parser);
    }
}

static uint32_t open_index(const RegexSpace *space) {
    for (uint32_t i = space->count; i > 0; i--) {
        const RegexToken *token = &space->tokens[i - 1];
        if (token->kind == regex_kind_open && token->link == regex_unlinked) {
            return i - 1;
        }
    }
    return 0;
}

static void close_group(RegexParser *parser) {
    RegexSpace *space = parser->space;
    regex_skip(&parser->scanner);
    uint32_t open = open_index(space);
    if (open == 0) {
        fail(parser);
        return;
    }
    add_token(parser, regex_kind_close, 0, 0);
    if (parser->scanner.failed) {
        return;
    }
    space->tokens[space->count - 1].link = open & regex_half_mask;
    space->tokens[open].link = (space->count - 1) & regex_half_mask;
    quantifier(parser, open);
}

static void open_group(RegexParser *parser) {
    RegexScanner *scanner = &parser->scanner;
    RegexGroup group = regex_group_capture;
    if (regex_eat(scanner, '?')) {
        uint32_t modifier = regex_next(scanner);
        group = modifier == ':' ? regex_group_plain : modifier == '=' ? regex_group_ahead : regex_group_ahead_not;
        if (modifier != ':' && modifier != '=' && modifier != '!') {
            fail(parser);
        }
    }
    add_token(parser, regex_kind_open, group, 0);
}

static void parse_class(RegexParser *parser) {
    RegexScanner *scanner = &parser->scanner;
    uint32_t flags = regex_eat(scanner, '^') ? regex_flag_negated : 0u;
    uint32_t offset = scanner->offset;
    uint32_t items = 0;
    for (uint32_t i = 0; i < regex_pattern_cap && !scanner->failed && regex_peek(scanner) != ']' && regex_peek(scanner) != regex_none; i++) {
        RegexItem item;
        if (!regex_read_item(scanner, &item)) {
            fail(parser);
        }
        items++;
    }
    if (!regex_eat(scanner, ']') || items == 0) {
        fail(parser);
        return;
    }
    add_token(parser, regex_kind_class, offset, flags);
}

static void parse_escape(RegexParser *parser) {
    RegexItem item;
    if (!regex_read_escape(&parser->scanner, false, &item)) {
        fail(parser);
    } else if (item.form == regex_form_anchor) {
        add_token(parser, regex_kind_anchor, item.low, 0);
    } else if (item.form == regex_form_table) {
        add_token(parser, regex_kind_escape, item.table, item.negated ? regex_flag_negated : 0u);
    } else {
        add_token(parser, regex_kind_point, item.low, 0);
    }
}

static void simple_atom(RegexParser *parser, uint32_t point) {
    if (point == '^') {
        add_token(parser, regex_kind_anchor, regex_anchor_start, 0);
    } else if (point == '$') {
        add_token(parser, regex_kind_anchor, regex_anchor_end, 0);
    } else if (point == '.') {
        add_token(parser, regex_kind_escape, regex_table_line, regex_flag_negated);
    } else if (listed(forbidden_letters, point) || point == regex_none) {
        fail(parser);
    } else {
        add_token(parser, regex_kind_point, point, 0);
    }
}

static void parse_atom(RegexParser *parser) {
    uint32_t point = regex_next(&parser->scanner);
    uint32_t before = parser->space->count;
    if (point == '(') {
        open_group(parser);
        return;
    }
    if (point == '[') {
        parse_class(parser);
    } else if (point == '\\') {
        parse_escape(parser);
    } else {
        simple_atom(parser, point);
    }
    if (!parser->scanner.failed && parser->space->count > before) {
        quantifier(parser, before);
    }
}

static void parse_step(RegexParser *parser) {
    uint32_t point = regex_peek(&parser->scanner);
    if (point == '|') {
        regex_skip(&parser->scanner);
        add_token(parser, regex_kind_bar, 0, 0);
    } else if (point == ')') {
        close_group(parser);
    } else {
        parse_atom(parser);
    }
}

static bool finish(RegexParser *parser) {
    RegexSpace *space = parser->space;
    if (parser->scanner.failed || regex_peek(&parser->scanner) != regex_none || open_index(space) != 0) {
        return false;
    }
    add_token(parser, regex_kind_close, 0, 0);
    if (parser->scanner.failed) {
        return false;
    }
    space->tokens[space->count - 1].link = 0;
    space->tokens[0].link = (space->count - 1) & regex_half_mask;
    return true;
}

bool regex_parse(RegexSpace *space, JuiBytes pattern) {
    RegexParser parser = {space, {pattern.bytes, pattern.length, 0, false}};
    space->pattern = pattern;
    space->count = 0;
    add_token(&parser, regex_kind_open, regex_group_plain, 0);
    for (uint32_t i = 0; i <= regex_pattern_cap && !parser.scanner.failed && regex_peek(&parser.scanner) != regex_none; i++) {
        parse_step(&parser);
    }
    return finish(&parser);
}
