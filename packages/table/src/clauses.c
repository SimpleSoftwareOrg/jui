#include "parts.h"

typedef struct {
    const uint8_t *word;
    uint32_t length;
} Word;

static const uint8_t word_asc[] = {'a', 's', 'c'};
static const uint8_t word_desc[] = {'d', 'e', 's', 'c'};
static const uint8_t word_contains[] = {'c', 'o', 'n', 't', 'a', 'i', 'n', 's'};
static const uint8_t word_equal[] = {'e', 'q'};
static const uint8_t word_at_least[] = {'g', 'e'};
static const uint8_t word_at_most[] = {'l', 'e'};
static const uint8_t comma[] = {','};
static const uint8_t colon[] = {':'};

static const Word operations[table_filter_kinds] = {
    [table_filter_contains] = {word_contains, sizeof word_contains},
    [table_filter_equal] = {word_equal, sizeof word_equal},
    [table_filter_at_least] = {word_at_least, sizeof word_at_least},
    [table_filter_at_most] = {word_at_most, sizeof word_at_most},
};

static bool same(TableBytes text, const uint8_t *word, uint32_t length) {
    bool equal = text.length == length;
    for (uint32_t i = 0; equal && i < length; i++) {
        equal = text.bytes[i] == word[i];
    }
    return equal;
}

static TableBytes part(TableBytes text, uint32_t start, uint32_t end) {
    TableBytes piece = {text.bytes + start, end > start ? end - start : 0};
    return piece;
}

static uint32_t until(TableBytes text, uint32_t from, uint32_t end, uint8_t stop) {
    uint32_t index = from;
    while (index < end && text.bytes[index] != stop) {
        index++;
    }
    return index;
}

static uint32_t direction(TableBytes word) {
    if (same(word, word_asc, sizeof word_asc)) {
        return table_sort_up;
    }
    return same(word, word_desc, sizeof word_desc) ? table_sort_down : table_sort_none;
}

static uint32_t operation(TableBytes word) {
    for (uint32_t i = 0; i < table_filter_kinds; i++) {
        if (same(word, operations[i].word, operations[i].length)) {
            return i;
        }
    }
    return table_filter_kinds;
}

static bool sort_clause(TableBytes text, uint32_t start, uint32_t end, TableClause *clause) {
    uint32_t split = until(text, start, end, ':');
    clause->start = start;
    clause->length = (split - start);
    clause->mark = (split < end ? direction(part(text, split + 1, end)) : table_sort_none);
    clause->value_start = end;
    clause->value_length = 0;
    return clause->length > 0 && clause->mark != table_sort_none;
}

static bool filter_clause(TableBytes text, uint32_t start, uint32_t end, TableClause *clause) {
    uint32_t first = until(text, start, end, ':');
    uint32_t second = first < end ? until(text, first + 1, end, ':') : end;
    clause->start = start;
    clause->length = (first - start);
    clause->mark = (second < end ? operation(part(text, first + 1, second)) : table_filter_kinds);
    clause->value_start = (second < end ? second + 1 : end);
    clause->value_length = (end - clause->value_start);
    return clause->length > 0 && clause->mark != table_filter_kinds;
}

static uint32_t clauses_of(TableBytes text, TableClause *clauses, uint32_t capacity, bool filters) {
    uint32_t count = 0;
    uint32_t start = 0;
    uint32_t length = table_less(text.length, table_text_cap);
    while (start < length && count < capacity) {
        uint32_t end = until(text, start, length, ',');
        bool kept = filters ? filter_clause(text, start, end, &clauses[count]) : sort_clause(text, start, end, &clauses[count]);
        count += kept ? 1 : 0;
        start = end + 1;
    }
    return count;
}

uint32_t table_sort_clauses(TableBytes text, TableClause *clauses, uint32_t capacity) {
    return clauses_of(text, clauses, capacity, false);
}

uint32_t table_filter_clauses(TableBytes text, TableClause *clauses, uint32_t capacity) {
    return clauses_of(text, clauses, capacity, true);
}

uint32_t table_sort_state(TableBytes text, TableBytes field) {
    TableClause clauses[table_clause_cap];
    uint32_t count = table_sort_clauses(text, clauses, table_clause_cap);
    for (uint32_t i = 0; i < count; i++) {
        if (same(part(text, clauses[i].start, clauses[i].start + clauses[i].length), field.bytes, field.length)) {
            return clauses[i].mark;
        }
    }
    return table_sort_none;
}

TableBytes table_sort_word(uint32_t mark) {
    TableBytes word = {word_desc, sizeof word_desc};
    if (mark == table_sort_up) {
        word.bytes = word_asc;
        word.length = sizeof word_asc;
    }
    return word;
}

static bool put_bytes(TableText *out, const uint8_t *bytes, uint32_t length) {
    if (out->length > out->capacity || length > out->capacity - out->length) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        out->bytes[out->length + i] = bytes[i];
    }
    out->length += length;
    return true;
}

static bool put_clause(TableText *out, TableBytes field, uint32_t state) {
    bool fine = out->length == 0 || put_bytes(out, comma, sizeof comma);
    fine = fine && put_bytes(out, field.bytes, field.length) && put_bytes(out, colon, sizeof colon);
    if (state == table_sort_up) {
        return fine && put_bytes(out, word_asc, sizeof word_asc);
    }
    return fine && put_bytes(out, word_desc, sizeof word_desc);
}

static bool put_edit(TableText *out, TableSortEdit edit) {
    return edit.state == table_sort_none || put_clause(out, edit.field, edit.state);
}

bool table_sort_edit(TableBytes old, TableSortEdit edit, TableText *out) {
    TableClause clauses[table_clause_cap];
    uint32_t count = edit.adds ? table_sort_clauses(old, clauses, table_clause_cap) : 0;
    bool placed = false;
    bool fine = true;
    out->length = 0;
    for (uint32_t i = 0; i < count && fine; i++) {
        TableBytes field = part(old, clauses[i].start, clauses[i].start + clauses[i].length);
        bool mine = same(field, edit.field.bytes, edit.field.length);
        fine = mine ? put_edit(out, edit) : put_clause(out, field, clauses[i].mark);
        placed = placed || mine;
    }
    return fine && (placed || put_edit(out, edit));
}
