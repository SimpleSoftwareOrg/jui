#include "core/regex/src/internal.h"

static void set_clear(uint64_t *set) {
    for (uint32_t i = 0; i < regex_set_words; i++) {
        set[i] = 0;
    }
}

static void set_add(uint64_t *set, uint32_t index) {
    set[index / regex_word_bits] |= (uint64_t)1 << (index % regex_word_bits);
}

static bool set_has(const uint64_t *set, uint32_t index) {
    return (set[index / regex_word_bits] >> (index % regex_word_bits) & 1) != 0;
}

static bool ends_alternative(const RegexSpace *space, uint32_t index) {
    uint8_t kind = space->tokens[index].kind;
    return kind == regex_kind_bar || kind == regex_kind_close;
}

static uint32_t next_alternative(const RegexSpace *space, uint32_t start) {
    uint32_t index = start;
    for (uint32_t i = 0; i < regex_token_cap && !ends_alternative(space, index); i++) {
        index = regex_term_end(space, index);
    }
    return space->tokens[index].kind == regex_kind_bar ? index + 1 : regex_none;
}

static bool plain_group(const RegexToken *token) {
    return token->kind == regex_kind_open && !regex_lookahead(token);
}

static bool single_term(const RegexSpace *space, uint32_t open) {
    uint32_t inner = open + 1;
    return !ends_alternative(space, inner) && regex_term_end(space, inner) == space->tokens[open].link;
}

static uint32_t unwrap_repeat(const RegexSpace *space, uint32_t index) {
    uint32_t current = index;
    for (uint32_t i = 0; i < regex_token_cap; i++) {
        const RegexToken *token = &space->tokens[current];
        if (regex_quantified(token)) {
            return current;
        }
        if (!plain_group(token) || !single_term(space, current)) {
            return regex_none;
        }
        current++;
    }
    return regex_none;
}

static uint32_t unwrap_alternation(const RegexSpace *space, uint32_t index) {
    uint32_t current = index;
    for (uint32_t i = 0; i < regex_token_cap; i++) {
        if (next_alternative(space, current + 1) != regex_none) {
            return current;
        }
        const RegexToken *inner = &space->tokens[current + 1];
        if (!plain_group(inner) || regex_quantified(inner) || !single_term(space, current)) {
            return regex_none;
        }
        current++;
    }
    return regex_none;
}

static void mark_alternatives(RegexSpace *space, uint32_t open) {
    uint32_t start = open + 1;
    for (uint32_t i = 0; i < regex_token_cap && start != regex_none; i++) {
        set_add(space->analysis.pending, start);
        start = next_alternative(space, start);
    }
}

static void first_alternative(RegexSpace *space, uint32_t start, uint64_t *set) {
    uint32_t index = start;
    for (uint32_t i = 0; i < regex_token_cap && !ends_alternative(space, index); i++) {
        const RegexToken *token = &space->tokens[index];
        if (regex_charset(token) && !regex_vanishes(token)) {
            set_add(set, index);
        } else if (plain_group(token) && !regex_vanishes(token)) {
            mark_alternatives(space, index);
        }
        if (regex_term_length(space, index) > 0) {
            return;
        }
        index = regex_term_end(space, index);
    }
}

static void first_set(RegexSpace *space, uint32_t start, uint64_t *set) {
    set_clear(set);
    set_clear(space->analysis.pending);
    set_add(space->analysis.pending, start);
    for (uint32_t i = start; i < space->count; i++) {
        if (set_has(space->analysis.pending, i)) {
            first_alternative(space, i, set);
        }
    }
}

static void chars_set(const RegexSpace *space, uint32_t repeat, uint64_t *set) {
    set_clear(set);
    const RegexToken *head = &space->tokens[repeat];
    uint32_t close = head->kind == regex_kind_open ? head->link : repeat + 1;
    uint32_t index = head->kind == regex_kind_open ? repeat + 1 : repeat;
    for (uint32_t i = 0; i < regex_token_cap && index < close; i++) {
        const RegexToken *token = &space->tokens[index];
        if (regex_vanishes(token) || regex_lookahead(token)) {
            index = regex_term_end(space, index);
            continue;
        }
        if (regex_charset(token)) {
            set_add(set, index);
        }
        index++;
    }
}

static bool sets_meet(const RegexSpace *space) {
    const RegexAnalysis *analysis = &space->analysis;
    for (uint32_t i = 0; i < space->count; i++) {
        if (!set_has(analysis->left, i)) {
            continue;
        }
        for (uint32_t j = 0; j < space->count; j++) {
            if (set_has(analysis->right, j) && regex_meet(space, i, j)) {
                return true;
            }
        }
    }
    return false;
}

static bool branch_meets(RegexSpace *space, uint32_t left) {
    first_set(space, left, space->analysis.left);
    uint32_t right = next_alternative(space, left);
    for (uint32_t i = 0; i < regex_token_cap && right != regex_none; i++) {
        first_set(space, right, space->analysis.right);
        if (sets_meet(space)) {
            return true;
        }
        right = next_alternative(space, right);
    }
    return false;
}

static bool branches_overlap(RegexSpace *space, uint32_t open) {
    uint32_t left = open + 1;
    for (uint32_t i = 0; i < regex_token_cap && left != regex_none; i++) {
        if (branch_meets(space, left)) {
            return true;
        }
        left = next_alternative(space, left);
    }
    return false;
}

static bool contains_unbounded(const RegexSpace *space, uint32_t open) {
    for (uint32_t i = open + 1; i < space->tokens[open].link; i++) {
        if (regex_unbounded(&space->tokens[i])) {
            return true;
        }
    }
    return false;
}

static bool any_nested(const RegexSpace *space) {
    for (uint32_t i = 0; i < space->count; i++) {
        const RegexToken *token = &space->tokens[i];
        bool multiple = regex_unbounded(token) || (regex_quantified(token) && token->maximum > 1);
        if (multiple && token->kind == regex_kind_open && contains_unbounded(space, i)) {
            return true;
        }
    }
    return false;
}

static bool any_overlapping(RegexSpace *space) {
    for (uint32_t i = 0; i < space->count; i++) {
        const RegexToken *token = &space->tokens[i];
        if (!regex_unbounded(token) || token->kind != regex_kind_open) {
            continue;
        }
        uint32_t group = unwrap_alternation(space, i);
        if (group != regex_none && branches_overlap(space, group)) {
            return true;
        }
    }
    return false;
}

static bool follows_overlap(RegexSpace *space, uint32_t repeat, uint32_t start) {
    chars_set(space, repeat, space->analysis.left);
    uint32_t index = start;
    for (uint32_t i = 0; i < regex_token_cap && !ends_alternative(space, index); i++) {
        uint32_t other = unwrap_repeat(space, index);
        if (other != regex_none && regex_unbounded(&space->tokens[other])) {
            chars_set(space, other, space->analysis.right);
            if (sets_meet(space)) {
                return true;
            }
        }
        if (regex_term_length(space, index) > 0) {
            return false;
        }
        index = regex_term_end(space, index);
    }
    return false;
}

static bool concat_adjacent(RegexSpace *space, uint32_t start) {
    uint32_t index = start;
    for (uint32_t i = 0; i < regex_token_cap && !ends_alternative(space, index); i++) {
        uint32_t repeat = unwrap_repeat(space, index);
        uint32_t after = regex_term_end(space, index);
        if (repeat != regex_none && regex_unbounded(&space->tokens[repeat]) && follows_overlap(space, repeat, after)) {
            return true;
        }
        index = after;
    }
    return false;
}

static bool any_adjacent(RegexSpace *space) {
    for (uint32_t i = 0; i < space->count; i++) {
        uint8_t kind = space->tokens[i].kind;
        if ((kind == regex_kind_open || kind == regex_kind_bar) && concat_adjacent(space, i + 1)) {
            return true;
        }
    }
    return false;
}

JuiRegexVerdict regex_check(RegexSpace *space) {
    regex_measure(space);
    if (any_nested(space)) {
        return jui_regex_nested;
    }
    if (any_overlapping(space)) {
        return jui_regex_overlapping;
    }
    if (any_adjacent(space)) {
        return jui_regex_adjacent;
    }
    return jui_regex_found;
}
