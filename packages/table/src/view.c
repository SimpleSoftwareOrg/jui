#include "parts.h"

enum {
    money_precision = 2,
    key_cap = 24
};

typedef struct {
    SdkNode column;
    TableClause clause;
} Bound;

typedef struct {
    SdkNode grid;
    uint32_t count;
    bool ordered;
    uint16_t order[table_sort_cap];
} View;

static const uint32_t fnv_basis = 2166136261u;
static const uint32_t fnv_prime = 16777619u;
static const uint8_t word_true[] = {'t', 'r', 'u', 'e'};

static View view = {sdk_node_none, 0, false, {0}};
static int64_t keys[table_sort_cap];
static TableClause clauses[table_clause_cap];
static Bound bounds[table_clause_cap];
static uint8_t clause_text[table_text_cap];
static uint8_t cell_text[table_cell_cap];
static uint8_t other_cell[table_cell_cap];
static SdkTextSpan read_span;

TableBytes table_read(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    read_span.buffer = out;
    read_span.capacity = capacity;
    read_span.offset = 0;
    uint32_t length = sdk_text_copy(node, slot, &read_span);
    uint32_t used = length < capacity ? length : capacity;
    TableBytes bytes = {out, used};
    return bytes;
}

static uint32_t hash_of(TableBytes text) {
    uint32_t hash = fnv_basis;
    for (uint32_t i = 0; i < text.length; i++) {
        hash = (hash ^ text.bytes[i]) * fnv_prime;
    }
    return hash;
}

static SdkNode column_of(SdkNode grid, TableBytes field) {
    uint32_t hash = hash_of(field);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (sdk_text_hash(column, table_data_column_field) == hash && sdk_text_length(column, table_data_column_field) == field.length) {
            return column;
        }
    }
    return sdk_node_none;
}

uint32_t table_type(SdkNode column) {
    int32_t type = sdk_number(column, table_data_column_type);
    return type > 0 ? (uint32_t)type : table_data_column_type_text;
}

uint32_t table_row_ref(SdkNode grid, uint32_t row, SdkNode column) {
    sdk_row_key(column, table_data_column_field);
    return sdk_row_field(grid, table_data_grid_rows, row);
}

static bool numeric(uint32_t type) {
    return type == table_data_column_type_number || type == table_data_column_type_money || type == table_data_column_type_boolean;
}

static int64_t row_key(SdkNode grid, uint32_t row, SdkNode column) {
    uint32_t type = table_type(column);
    uint32_t field = table_row_ref(grid, row, column);
    if (numeric(type)) {
        return sdk_number(grid, field);
    }
    TableBytes text = table_read(grid, field, cell_text, key_cap);
    return type == table_data_column_type_date ? table_digits_key(text) : table_text_key(text);
}

static int64_t number_bound(TableBytes bound, uint32_t type) {
    int64_t value = 0;
    if (type == table_data_column_type_boolean) {
        TableBytes truth = {word_true, sizeof word_true};
        return table_text_passes(bound, table_filter_equal, truth) ? 1 : 0;
    }
    return table_parse_fixed(bound, type == table_data_column_type_money ? money_precision : 0, &value) ? value : INT64_MIN;
}

static bool row_passes(SdkNode grid, uint32_t row, const Bound *bound, TableBytes text) {
    uint32_t type = table_type(bound->column);
    TableBytes value = {text.bytes + bound->clause.value_start, bound->clause.value_length};
    uint32_t field = table_row_ref(grid, row, bound->column);
    if (numeric(type) && bound->clause.mark != table_filter_contains) {
        int64_t limit = number_bound(value, type);
        return limit != INT64_MIN && table_number_passes(sdk_number(grid, field), bound->clause.mark, limit);
    }
    return table_text_passes(table_read(grid, field, cell_text, table_cell_cap), bound->clause.mark, value);
}

static uint32_t bind(SdkNode grid, TableBytes text, bool filters) {
    uint32_t count = filters ? table_filter_clauses(text, clauses, table_clause_cap) : table_sort_clauses(text, clauses, table_clause_cap);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < count; i++) {
        TableBytes field = {text.bytes + clauses[i].start, clauses[i].length};
        bounds[kept].column = column_of(grid, field);
        bounds[kept].clause = clauses[i];
        kept += bounds[kept].column != sdk_node_none ? 1 : 0;
    }
    return kept;
}

static bool passes_all(SdkNode grid, uint32_t row, uint32_t count) {
    TableBytes text = {clause_text, table_text_cap};
    bool passes = true;
    for (uint32_t i = 0; passes && i < count; i++) {
        passes = row_passes(grid, row, &bounds[i], text);
    }
    return passes;
}

static void filter_rows(SdkNode grid, uint32_t total) {
    uint32_t count = bind(grid, table_read(grid, table_data_grid_filter, clause_text, table_text_cap), true);
    view.count = 0;
    for (uint32_t row = 0; row < total; row++) {
        if (count == 0 || passes_all(grid, row, count)) {
            view.order[view.count] = row & UINT16_MAX;
            view.count++;
        }
    }
}

static void sort_rows(SdkNode grid) {
    uint32_t count = bind(grid, table_read(grid, table_data_grid_sort, clause_text, table_text_cap), false);
    for (uint32_t i = count; i > 0; i--) {
        SdkNode column = bounds[i - 1].column;
        bool descending = bounds[i - 1].clause.mark == table_sort_down;
        for (uint32_t j = 0; j < view.count; j++) {
            keys[j] = row_key(grid, view.order[j], column);
        }
        if (table_type(column) == table_data_column_type_text) {
            TableTextSort sort = {0, grid, column, cell_text, other_cell, table_cell_cap, descending};
            table_sort_texts(keys, view.order, view.count, &sort);
        } else {
            table_sort_order(keys, view.order, view.count, descending);
        }
    }
}

void table_build_view(SdkNode grid) {
    uint32_t total = sdk_list_count(grid, table_data_grid_rows);
    view.grid = grid;
    view.ordered = total <= table_sort_cap;
    view.count = total;
    if (view.ordered) {
        filter_rows(grid, total);
        sort_rows(grid);
    }
}

static void viewed(SdkNode grid) {
    if (view.grid != grid) {
        table_build_view(grid);
    }
}

uint32_t table_row_count(SdkNode grid) {
    viewed(grid);
    return view.count;
}

uint32_t table_data_row(SdkNode grid, uint32_t index) {
    viewed(grid);
    return view.ordered && index < view.count ? view.order[index] : index;
}
