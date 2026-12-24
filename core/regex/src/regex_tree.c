#include "core/regex/src/internal.h"

enum {
    group_bits = 8,
    group_mask = 0xFF
};

uint32_t regex_term_end(const RegexSpace *space, uint32_t index) {
    const RegexToken *token = &space->tokens[index];
    if (token->kind == regex_kind_open) {
        return token->link + 1u;
    }
    return index + 1;
}

bool regex_charset(const RegexToken *token) {
    return token->kind == regex_kind_point || token->kind == regex_kind_class || token->kind == regex_kind_escape;
}

bool regex_lookahead(const RegexToken *token) {
    uint32_t group = token->value & group_mask;
    return token->kind == regex_kind_open && (group == regex_group_ahead || group == regex_group_ahead_not);
}

bool regex_quantified(const RegexToken *token) {
    return (token->flags & regex_flag_quantified) != 0;
}

bool regex_unbounded(const RegexToken *token) {
    return (token->flags & regex_flag_unbounded) != 0;
}

bool regex_vanishes(const RegexToken *token) {
    return regex_quantified(token) && !regex_unbounded(token) && token->maximum == 0;
}

uint32_t regex_body_length(const RegexSpace *space, uint32_t index) {
    const RegexToken *token = &space->tokens[index];
    if (regex_charset(token)) {
        return 1;
    }
    if (token->kind == regex_kind_open && !regex_lookahead(token)) {
        return token->value >> group_bits;
    }
    return 0;
}

static uint32_t smaller(uint32_t left, uint32_t right) {
    return left < right ? left : right;
}

uint32_t regex_term_length(const RegexSpace *space, uint32_t index) {
    const RegexToken *token = &space->tokens[index];
    uint32_t body = smaller(regex_body_length(space, index), regex_length_cap);
    uint32_t factor = regex_quantified(token) ? token->minimum : 1;
    if (body != 0 && factor > regex_length_cap / body) {
        return regex_length_cap;
    }
    return smaller(body * factor, regex_length_cap);
}

static uint32_t region_length(const RegexSpace *space, uint32_t open) {
    uint32_t close = space->tokens[open].link;
    uint32_t best = regex_length_cap;
    uint32_t sum = 0;
    uint32_t index = open + 1;
    for (uint32_t i = 0; i < regex_token_cap && index < close; i++) {
        if (space->tokens[index].kind == regex_kind_bar) {
            best = smaller(best, sum);
            sum = 0;
            index++;
        } else {
            sum = smaller(sum + regex_term_length(space, index), regex_length_cap);
            index = regex_term_end(space, index);
        }
    }
    return smaller(best, sum);
}

void regex_measure(RegexSpace *space) {
    for (uint32_t i = 0; i < space->count; i++) {
        RegexToken *close = &space->tokens[i];
        if (close->kind != regex_kind_close) {
            continue;
        }
        RegexToken *open = &space->tokens[close->link];
        open->value = (open->value & group_mask) | (region_length(space, close->link) << group_bits);
    }
}

void regex_fail(RegexParser *parser) {
    parser->scanner.failed = true;
}

void regex_add_token(RegexParser *parser, uint32_t kind, uint32_t value, uint32_t flags) {
    RegexSpace *space = parser->space;
    if (space->count >= regex_token_cap) {
        regex_fail(parser);
        return;
    }
    space->tokens[space->count] = (RegexToken){value, regex_unlinked, 0, 0, kind & regex_byte_mask, flags & regex_byte_mask};
    space->count++;
}

bool regex_ends_alternative(const RegexSpace *space, uint32_t index) {
    uint8_t kind = space->tokens[index].kind;
    return kind == regex_kind_bar || kind == regex_kind_close;
}

uint32_t regex_next_alternative(const RegexSpace *space, uint32_t start) {
    uint32_t index = start;
    for (uint32_t i = 0; i < regex_token_cap && !regex_ends_alternative(space, index); i++) {
        index = regex_term_end(space, index);
    }
    return space->tokens[index].kind == regex_kind_bar ? index + 1 : regex_none;
}
