#include "core/regex/src/internal.h"

static bool meet_table(const RegexSpace *space, uint32_t left, uint32_t right, uint32_t table) {
    uint32_t count = 0;
    const RegexRange *ranges = regex_table_ranges(table, &count);
    for (uint32_t i = 0; i < count; i++) {
        if (regex_both(space, left, right, ranges[i].low) || regex_both(space, left, right, (uint32_t)ranges[i].high + 1u)) {
            return true;
        }
    }
    return false;
}

static bool meet_item(const RegexSpace *space, uint32_t left, uint32_t right, const RegexItem *item) {
    if (item->form == regex_form_table) {
        return meet_table(space, left, right, item->table);
    }
    return regex_both(space, left, right, item->low) || regex_both(space, left, right, item->high + 1);
}

static bool meet_class(const RegexSpace *space, uint32_t source, uint32_t left, uint32_t right) {
    RegexScanner scanner = regex_class_scanner(space, &space->tokens[source]);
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

__attribute__((minsize)) static bool meet_token(const RegexSpace *space, uint32_t source, uint32_t left, uint32_t right) {
    const RegexToken *token = &space->tokens[source];
    if (token->kind == regex_kind_point) {
        return regex_both(space, left, right, token->value) || regex_both(space, left, right, token->value + 1);
    }
    if (token->kind == regex_kind_escape) {
        return meet_table(space, left, right, token->value);
    }
    return meet_class(space, source, left, right);
}

bool regex_meet(const RegexSpace *space, uint32_t left, uint32_t right) {
    if (regex_both(space, left, right, 0) || regex_both(space, left, right, regex_surrogate_high + 1)) {
        return true;
    }
    return meet_token(space, left, left, right) || meet_token(space, right, left, right);
}
