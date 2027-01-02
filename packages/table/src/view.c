#include "parts.h"
#include "rt/conv.h"

enum {
    key_cap = 24,
    clause_cap = 64,
    name_length_bits = 31
};

static const uint32_t fnv_prime = 16777619u;
static const uint8_t word_true[] = {'t', 'r', 'u', 'e'};

typedef struct {
    SdkNode grid;
    SdkNode column;
    uint32_t slot;
    uint32_t total;
    uint32_t base;
    uint32_t offset;
    uint32_t kept;
    uint32_t named;
    TableBytes text;
    TableClause clause;
} ClauseWalk;

static int64_t keys[table_sort_cap];
static ClauseWalk walk;
static uint16_t named[clause_cap];
static uint8_t clause_text[table_text_cap];
static uint8_t cell_text[table_cell_cap];

TableBytes table_read(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    SdkTextSpan read_span = {out, capacity, 0};
    uint32_t length = sdk_text_copy(node, slot, &read_span);
    uint32_t used = length < capacity ? length : capacity;
    TableBytes bytes = {out, used};
    return bytes;
}

void table_fold(SdkNode node, uint8_t *text, uint32_t length) {
    SdkTextSpan read_span = {text, length, 0};
    sdk_text_fold(node, &read_span);
}

TableBytes table_read_small(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    TableBytes bytes = table_read(node, slot, out, capacity);
    table_fold(node, out, bytes.length);
    return bytes;
}

_Static_assert(sizeof keys >= table_text_cap, "an edited sort fits in the room of the keys");

uint8_t *table_edit_room(void) {
    return (uint8_t *)keys;
}

TableBytes table_control_bytes(SdkNode grid, uint32_t slot) {
    return table_read(grid, slot, clause_text, table_text_cap);
}

TableBytes table_cell_bytes(SdkNode grid, uint32_t field) {
    return table_read(grid, field, cell_text, table_cell_cap);
}

static uint32_t hash_of(TableBytes text) {
    uint32_t hash = table_hash_basis;
    for (uint32_t i = 0; i < text.length; i++) {
        hash = (hash ^ text.bytes[i]) * fnv_prime;
    }
    return hash;
}

static int64_t name_key(uint32_t hash, uint32_t length) {
    return (int64_t)hash << name_length_bits | length;
}

static int64_t field_key(SdkNode grid, uint32_t place) {
    SdkNode column = sdk_child(grid, place);
    return name_key(sdk_text_hash(column, table_data_column_field), sdk_text_length(column, table_data_column_field));
}

static void keep_fields(SdkNode grid) {
    uint32_t count = table_less(sdk_child_count(grid), table_sort_cap);
    for (uint32_t i = 0; i < count; i++) {
        keys[i] = field_key(grid, i);
    }
}

static SdkNode column_of(SdkNode grid, TableBytes field) {
    int64_t wanted = name_key(hash_of(field), field.length);
    uint32_t count = sdk_child_count(grid);
    for (uint32_t i = 0; i < count; i++) {
        if ((i < table_sort_cap ? keys[i] : field_key(grid, i)) == wanted) {
            return sdk_child(grid, i);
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

static bool text_keyed(uint32_t type) {
    return !numeric(type) && type != table_data_column_type_date;
}

static int64_t cell_number(SdkNode grid, uint32_t field, uint32_t type) {
    return type == table_data_column_type_boolean ? sdk_number(grid, field) : sdk_number_wide(grid, field);
}

static bool valueless(SdkNode grid, uint32_t field, uint32_t type) {
    return type != table_data_column_type_boolean && !text_keyed(type) && sdk_text_length(grid, field) == 0;
}

static int64_t row_key(SdkNode grid, uint32_t row, SdkNode column, bool descending) {
    uint32_t type = table_type(column);
    uint32_t field = table_row_ref(grid, row, column);
    if (valueless(grid, field, type)) {
        return descending ? INT64_MIN : INT64_MAX;
    }
    if (numeric(type)) {
        return cell_number(grid, field, type);
    }
    TableBytes text = table_read_small(grid, field, cell_text, key_cap);
    return text_keyed(type) ? table_text_key(text) : table_digits_key(text);
}

static int64_t number_bound(TableBytes bound, SdkNode column) {
    int64_t value = 0;
    if (table_type(column) == table_data_column_type_boolean) {
        TableBytes truth = {word_true, sizeof word_true};
        return table_text_passes(bound, table_filter_equal, truth) ? 1 : 0;
    }
    return table_parse_fixed(bound, table_decimals(column), &value) ? value : INT64_MIN;
}

_Static_assert((table_data_column_type_enum + 1) * table_filter_kinds <= 32, "filter fit mask fits in uint32_t");

static bool fits(uint32_t type, uint32_t operation) {
    const uint32_t text_ops = (1u << table_filter_contains) | (1u << table_filter_equal);
    const uint32_t ordered_ops = (1u << table_filter_equal) | (1u << table_filter_at_least) | (1u << table_filter_at_most);
    const uint32_t equal_ops = 1u << table_filter_equal;
    const uint32_t table = (text_ops << (table_data_column_type_text * table_filter_kinds))
        | (ordered_ops << (table_data_column_type_number * table_filter_kinds))
        | (ordered_ops << (table_data_column_type_money * table_filter_kinds))
        | (ordered_ops << (table_data_column_type_date * table_filter_kinds))
        | (equal_ops << (table_data_column_type_boolean * table_filter_kinds))
        | (equal_ops << (table_data_column_type_enum * table_filter_kinds));
    return type <= table_data_column_type_enum && operation < table_filter_kinds
        && (table >> (type * table_filter_kinds + operation) & 1u) != 0;
}

static bool row_passes(uint32_t row) {
    SdkNode grid = walk.grid;
    uint32_t type = table_type(walk.column);
    TableClause clause = walk.clause;
    TableBytes value = {walk.text.bytes + clause.value_start, clause.value_length};
    uint32_t field = table_row_ref(grid, row, walk.column);
    if (valueless(grid, field, type)) {
        return type == table_data_column_type_date && clause.mark == table_filter_equal && value.length == 0;
    }
    if (numeric(type)) {
        int64_t limit = number_bound(value, walk.column);
        return limit != INT64_MIN && table_number_passes(cell_number(grid, field, type), clause.mark, limit);
    }
    if (clause.mark != table_filter_contains) {
        return table_text_passes(table_read(grid, field, cell_text, table_cell_cap), clause.mark, value);
    }
    table_fold(grid, clause_text + clause.value_start, clause.value_length);
    return table_text_passes(table_read_small(grid, field, cell_text, table_cell_cap), clause.mark, value);
}

static void read_window(void) {
    SdkTextSpan span = {clause_text, table_text_cap, walk.base};
    walk.total = sdk_text_copy(walk.grid, walk.slot, &span);
    walk.text.length = table_less(walk.total > walk.base ? walk.total - walk.base : 0, table_text_cap);
    walk.offset = 0;
}

static void walk_clauses(SdkNode grid, uint32_t slot) {
    walk.grid = grid;
    walk.slot = slot;
    walk.base = 0;
    walk.kept = 0;
    walk.named = 0;
    walk.text.bytes = clause_text;
    read_window();
    if (walk.total > 0) {
        keep_fields(grid);
    }
}

static void next_window(void) {
    walk.base += walk.offset;
    read_window();
}

static void skip_cut(void) {
    do {
        walk.offset = walk.text.length;
        next_window();
        while (walk.offset < walk.text.length && walk.text.bytes[walk.offset] != ',') {
            walk.offset++;
        }
    } while (walk.offset == walk.text.length && walk.base + walk.offset < walk.total);
    walk.offset++;
}

static bool any_left(void) {
    if (walk.offset > walk.text.length && walk.base + walk.text.length < walk.total) {
        skip_cut();
    }
    if (walk.offset >= walk.text.length && walk.base + walk.offset < walk.total) {
        next_window();
    }
    return walk.offset < walk.text.length && walk.kept <= clause_cap;
}

static bool name_column(void) {
    for (uint32_t i = 0; i < walk.named; i++) {
        if (named[i] >> 1 == walk.column) {
            return false;
        }
    }
    if (walk.named < clause_cap) {
        uint32_t entry = walk.column << 1 | (walk.clause.mark == table_sort_down ? 1u : 0);
        named[walk.named] = entry & UINT16_MAX;
        walk.named++;
    }
    return true;
}

static bool bound(bool filters) {
    TableBytes field = {walk.text.bytes + walk.clause.start, walk.clause.length};
    walk.column = column_of(walk.grid, field);
    if (walk.column == sdk_node_none || (filters && !fits(table_type(walk.column), walk.clause.mark))) {
        return false;
    }
    bool counts = name_column() || filters;
    walk.kept += counts ? 1 : 0;
    return counts;
}

static bool step(void) {
    bool filters = walk.slot == table_data_grid_filter;
    bool kept = filters ? table_filter_clause(walk.text, walk.offset, &walk.clause) : table_sort_clause(walk.text, walk.offset, &walk.clause);
    uint32_t end = table_clause_end(&walk.clause);
    if (walk.offset > 0 && end == walk.text.length && walk.base + end < walk.total) {
        next_window();
        return false;
    }
    walk.offset = end + 1;
    return kept && bound(filters);
}

static bool next_clause(void) {
    bool found = false;
    while (!found && any_left()) {
        found = step();
    }
    return found;
}

uint32_t table_name_columns(SdkNode grid, uint32_t slot) {
    walk_clauses(grid, slot);
    while (next_clause()) {
        continue;
    }
    return walk.named;
}

SdkNode table_named_column(uint32_t index) {
    return named[index] >> 1;
}

bool table_filtered(SdkNode grid) {
    if (sdk_list_count(grid, table_data_grid_rows) > table_sort_cap || sdk_text_length(grid, table_data_grid_filter) == 0) {
        return false;
    }
    walk_clauses(grid, table_data_grid_filter);
    return next_clause();
}

static void keep_passing(TableView *slot) {
    uint8_t *order = table_order(slot);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < slot->count; i++) {
        if (row_passes(order[i])) {
            order[kept] = order[i];
            kept++;
        }
    }
    slot->count = kept;
}

void table_view_filter(TableView *slot, SdkNode grid, uint32_t total) {
    uint8_t *order = table_order(slot);
    (void)table_name_columns(grid, table_data_grid_filter);
    slot->count = walk.kept <= clause_cap ? total : 0;
    for (uint32_t row = 0; row < total; row++) {
        order[row] = conv_low_u8(row);
    }
    walk_clauses(grid, table_data_grid_filter);
    while (slot->count > 0 && next_clause()) {
        keep_passing(slot);
    }
}

static void sort_by(TableView *slot, uint32_t entry) {
    bool descending = (entry & 1) != 0;
    uint8_t *order = table_order(slot);
    walk.column = entry >> 1;
    for (uint32_t j = 0; j < slot->count; j++) {
        keys[j] = row_key(walk.grid, order[j], walk.column, descending);
    }
    if (text_keyed(table_type(walk.column))) {
        TableTextSort sort = {0, walk.grid, walk.column, cell_text, clause_text, table_cell_cap, descending};
        table_sort_texts(keys, order, slot->count, &sort);
    } else {
        table_sort_order(keys, order, slot->count, descending);
    }
}

void table_view_sort(TableView *slot, SdkNode grid) {
    for (uint32_t i = table_name_columns(grid, table_data_grid_sort); i > 0; i--) {
        sort_by(slot, named[i - 1]);
    }
}
