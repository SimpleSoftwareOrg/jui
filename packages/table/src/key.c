#include "parts.h"

enum {
    view_cache_cap = 2,
    hash_word_bits = 32,
    hash_byte_bits = 8,
    hash_byte_mask = 255
};

static const uint32_t fnv_prime = 16777619u;

static uint32_t hash_bytes(uint32_t hash, TableBytes text) {
    for (uint32_t i = 0; i < text.length; i++) {
        hash = (hash ^ text.bytes[i]) * fnv_prime;
    }
    return hash;
}

static uint32_t hash_bits(uint32_t hash, uint32_t value) {
    for (uint32_t shift = 0; shift < hash_word_bits; shift += hash_byte_bits) {
        hash = (hash ^ (value >> shift & hash_byte_mask)) * fnv_prime;
    }
    return hash;
}

static uint32_t hash_text(uint32_t hash, TableBytes text) {
    return hash_bytes(hash_bits(hash, text.length), text);
}

static uint32_t hash_control(uint32_t hash, SdkNode grid, uint32_t slot) {
    return hash_text(hash, table_control_bytes(grid, slot));
}

static bool numeric(uint32_t type) {
    return type == table_data_column_type_number || type == table_data_column_type_money || type == table_data_column_type_boolean;
}

static uint32_t hash_columns(uint32_t hash, SdkNode grid) {
    uint32_t count = sdk_child_count(grid);
    hash = hash_bits(hash, count);
    for (uint32_t i = 0; i < count; i++) {
        SdkNode column = sdk_child(grid, i);
        hash = hash_bits(hash, sdk_text_hash(column, table_data_column_field));
        hash = hash_bits(hash, table_type(column));
        hash = hash_bits(hash, table_decimals(column));
    }
    return hash;
}

static SdkNode column_of(SdkNode grid, TableBytes field) {
    uint32_t hash = hash_bytes(table_hash_basis, field);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (sdk_text_hash(column, table_data_column_field) == hash && sdk_text_length(column, table_data_column_field) == field.length) {
            return column;
        }
    }
    return sdk_node_none;
}

static uint32_t hash_cell(uint32_t hash, SdkNode grid, uint32_t row, SdkNode column) {
    uint32_t field = table_row_ref(grid, row, column);
    if (numeric(table_type(column))) {
        hash = hash_bits(hash, (uint32_t)sdk_number(grid, field));
    }
    TableBytes text = table_cell_bytes(grid, field);
    return hash_bytes(hash_bits(hash, text.length), text);
}

static uint32_t hash_column_cells(uint32_t hash, SdkNode grid, SdkNode column, uint32_t total) {
    for (uint32_t row = 0; row < total; row++) {
        hash = hash_cell(hash, grid, row, column);
    }
    return hash;
}

static uint32_t hash_bound(uint32_t hash, SdkNode grid, TableBytes text, bool filters) {
    uint32_t offset = 0;
    uint32_t total = sdk_list_count(grid, table_data_grid_rows);
    for (uint32_t seen = 0; seen < table_clause_cap && offset < text.length; seen++) {
        TableBytes rest = {text.bytes + offset, text.length - offset};
        TableClause clause;
        uint32_t count = filters ? table_filter_clauses(rest, &clause, 1) : table_sort_clauses(rest, &clause, 1);
        if (count == 0) {
            break;
        }
        TableBytes field = {rest.bytes + clause.start, clause.length};
        SdkNode column = column_of(grid, field);
        if (column != sdk_node_none) {
            hash = hash_column_cells(hash, grid, column, total);
        }
        uint32_t end = clause.value_start + clause.value_length;
        offset += end < rest.length ? end + 1 : rest.length;
    }
    return hash;
}

uint32_t table_view_key(SdkNode grid) {
    TableBytes filter = table_control_bytes(grid, table_data_grid_filter);
    uint32_t hash = hash_text(table_hash_basis, filter);
    uint32_t total = sdk_list_count(grid, table_data_grid_rows);
    hash = hash_columns(hash, grid);
    hash = hash_bits(hash, total);
    if (total > table_sort_cap) {
        return hash_control(hash, grid, table_data_grid_sort);
    }
    hash = hash_bound(hash, grid, filter, true);
    TableBytes sort = table_control_bytes(grid, table_data_grid_sort);
    hash = hash_text(hash, sort);
    return hash_bound(hash, grid, sort, false);
}

static TableView views[view_cache_cap];
static uint32_t view_clock;
static uint32_t view_active;
static uint32_t view_builds;

static uint32_t view_index(uint64_t identity) {
    uint32_t oldest = UINT32_MAX;
    uint32_t victim = 0;
    for (uint32_t i = 0; i < view_cache_cap; i++) {
        if (views[i].recent != 0 && views[i].identity == identity) {
            return i;
        }
        if (views[i].recent < oldest) {
            oldest = views[i].recent;
            victim = i;
        }
    }
    return victim;
}

void table_rebuild_view(TableView *slot, SdkNode grid, uint32_t key) {
    uint32_t total = sdk_list_count(grid, table_data_grid_rows);
    slot->sized = false;
    slot->identity = sdk_identity(grid);
    slot->key = key;
    slot->ordered = total <= table_sort_cap;
    slot->count = total;
    if (slot->ordered) {
        table_view_filter(slot, grid, total);
        table_view_sort(slot, grid);
    }
}

static void view_touch(TableView *slot, uint32_t revision) {
    view_clock++;
    slot->recent = view_clock;
    slot->sized = slot->sized && slot->revision == revision;
    slot->revision = revision;
}

static void note_stuck(TableView *slot, SdkNode grid) {
    slot->stuck = !slot->ordered && sdk_acts(grid, table_data_grid_action, 0) == 0;
    slot->set = slot->stuck && sdk_text_length(grid, table_data_grid_sort) + sdk_text_length(grid, table_data_grid_filter) > 0;
}

void table_build_view(SdkNode grid) {
    uint64_t identity = sdk_identity(grid);
    uint32_t index = view_index(identity);
    TableView *slot = &views[index];
    view_active = index;
    uint32_t revision = sdk_content_revision();
    bool same = slot->recent != 0 && slot->identity == identity;
    if (same && slot->revision == revision) {
        view_touch(slot, revision);
        return;
    }
    uint32_t key = table_view_key(grid);
    view_touch(slot, revision);
    slot->followed = false;
    if (!same || slot->key != key) {
        table_rebuild_view(slot, grid, key);
        view_builds++;
    }
    note_stuck(slot, grid);
}

static void viewed(SdkNode grid) {
    if (views[view_active].recent == 0 || views[view_active].identity != sdk_identity(grid)) {
        table_build_view(grid);
    }
}

bool table_stuck(SdkNode grid) {
    viewed(grid);
    return views[view_active].stuck;
}

bool table_noted(SdkNode grid) {
    bool noted = table_stuck(grid) && views[view_active].set;
    for (uint32_t i = 0; table_stuck(grid) && i < sdk_child_count(grid); i++) {
        noted |= table_column_sort(sdk_child(grid, i)) == table_sort_asked;
    }
    return noted;
}

bool table_figures_known(SdkNode grid) {
    viewed(grid);
    TableView *slot = &views[view_active];
    bool known = slot->sized;
    slot->sized = slot->ordered;
    return known;
}

bool table_texts_known(SdkNode grid) {
    viewed(grid);
    TableView *slot = &views[view_active];
    uint32_t hash = hash_bits(table_hash_basis, (uint32_t)slot->identity);
    for (uint32_t i = 0; slot->ordered && i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_free_column(column) && !table_holds_figures(column)) {
            hash = hash_column_cells(hash, grid, column, sdk_list_count(grid, table_data_grid_rows));
        }
    }
    bool known = slot->ordered && slot->texts == hash;
    slot->texts = hash;
    return known;
}

uint32_t table_view_builds(void) {
    return view_builds;
}

uint32_t table_row_count(SdkNode grid) {
    viewed(grid);
    return views[view_active].count;
}

bool table_followed(SdkNode grid) {
    viewed(grid);
    const TableView *slot = &views[view_active];
    bool here = slot->followed_state == sdk_state(grid) && slot->followed_mark == sdk_mark(grid);
    return slot->followed && here && slot->revision == sdk_content_revision();
}

void table_note_followed(SdkNode grid) {
    viewed(grid);
    TableView *slot = &views[view_active];
    slot->followed = slot->revision == sdk_content_revision();
    slot->followed_state = sdk_state(grid);
    slot->followed_mark = sdk_mark(grid);
}

uint32_t table_data_row(SdkNode grid, uint32_t index) {
    viewed(grid);
    TableView *slot = &views[view_active];
    return slot->ordered && index < slot->count ? slot->order[index] : index;
}
