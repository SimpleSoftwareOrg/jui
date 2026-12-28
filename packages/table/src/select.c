#include "parts.h"

void table_report_view(SdkNode grid, uint32_t first, uint32_t count) {
    sdk_visible_range(grid, table_data_grid_rows, first, count);
}

bool table_shift_held(void) {
    return (sdk_modifiers() & sdk_modifier_shift) != 0;
}

static const char default_key[] = "id";

static uint32_t key_slot(SdkNode grid) {
    if (sdk_text_length(grid, table_data_grid_row_key) > 0) {
        return table_data_grid_row_key;
    }
    sdk_scratch_clear();
    table_speak_bytes(default_key, sizeof default_key - 1);
    return sdk_ref_scratch;
}

static uint32_t key_ref(SdkNode grid, uint32_t row) {
    sdk_row_key(grid, key_slot(grid));
    return sdk_row_field(grid, table_data_grid_rows, row);
}

bool table_row_known(SdkNode grid, uint32_t row) {
    return sdk_text_length(grid, key_ref(grid, row)) > 0;
}

uint32_t table_row_part(SdkNode grid, uint32_t row) {
    uint32_t key = sdk_text_hash(grid, key_ref(grid, row));
    return key != table_hash_basis ? key | 1 : (row + 1) * table_halves;
}

uint32_t table_cell_name(SdkNode grid, uint32_t row, SdkNode column) {
    if (row >= sdk_list_count(grid, table_data_grid_rows)) {
        return 0;
    }
    uint32_t name = table_row_part(grid, row);
    if (!table_part_is_key(name)) {
        name += sdk_text_hash(grid, table_figure_text(sdk_number_wide(grid, table_row_ref(grid, row, column)), table_decimals(column))) * table_halves;
    }
    return name;
}

bool table_part_is_key(uint32_t part) {
    return part % table_halves == 1;
}

bool table_selected(SdkNode grid, uint32_t row) {
    return sdk_list_has(grid, grid, table_data_grid_selection, key_ref(grid, row)) != 0;
}

static void flip(SdkNode grid, uint32_t source, bool *joined) {
    if (*joined) {
        sdk_history_join(grid);
    }
    sdk_list_flip(grid, grid, table_data_grid_selection, source);
    *joined = true;
}

static void empty_list(SdkNode grid, bool *joined) {
    for (uint32_t left = sdk_list_count(grid, table_data_grid_selection); left > 0; left--) {
        flip(grid, sdk_option(table_data_grid_selection, left - 1, sdk_option_value), joined);
    }
}

static void pick_one(SdkNode grid, uint32_t row) {
    if (sdk_list_count(grid, table_data_grid_selection) == 1 && table_selected(grid, row)) {
        return;
    }
    bool joined = false;
    empty_list(grid, &joined);
    flip(grid, key_ref(grid, row), &joined);
}

void table_select(SdkNode grid, uint32_t row, bool toggles) {
    if (toggles) {
        sdk_list_flip(grid, grid, table_data_grid_selection, key_ref(grid, row));
    } else {
        pick_one(grid, row);
    }
}

static void set_row(SdkNode grid, uint32_t index, bool chosen) {
    uint32_t row = table_data_row(grid, index);
    if (table_selected(grid, row) != chosen) {
        table_select(grid, row, true);
    }
}

void table_select_range(SdkNode grid, uint32_t anchor, uint32_t cursor) {
    uint32_t low = table_less(anchor, cursor);
    uint32_t high = table_more(anchor, cursor);
    sdk_list_pick(grid, grid, table_data_grid_selection, key_ref(grid, table_data_row(grid, anchor)));
    for (uint32_t index = low; index <= high && index < table_row_count(grid); index++) {
        set_row(grid, index, true);
    }
}

static uint32_t selected_shown(const TableView *slot, SdkNode grid, uint32_t shown) {
    uint32_t visible = 0;
    for (uint32_t index = 0; index < shown; index++) {
        uint32_t row = slot->ordered ? slot->order[index] : index;
        visible += table_selected(grid, row) ? 1 : 0;
    }
    return visible;
}

uint32_t table_count_hidden(const TableView *slot, SdkNode grid) {
    uint32_t full = sdk_list_count(grid, table_data_grid_rows);
    uint32_t shown = slot->count;
    if (full > table_sort_cap || shown >= full || sdk_list_count(grid, table_data_grid_selection) == 0) {
        return 0;
    }
    uint32_t total = 0;
    for (uint32_t row = 0; row < full; row++) {
        if (!table_row_known(grid, row)) {
            return 0;
        }
        total += table_selected(grid, row) ? 1 : 0;
    }
    uint32_t visible = selected_shown(slot, grid, shown);
    return total > visible ? total - visible : 0;
}

uint32_t table_select_state(SdkNode grid) {
    uint32_t total = table_row_count(grid);
    uint32_t chosen = sdk_list_count(grid, table_data_grid_selection);
    if (total == 0 || chosen == 0) {
        return table_check_off;
    }
    if (total > table_sort_cap) {
        return chosen >= total ? table_check_on : table_check_mixed;
    }
    uint32_t marked = 0;
    for (uint32_t index = 0; index < total; index++) {
        marked += table_selected(grid, table_data_row(grid, index)) ? 1 : 0;
    }
    if (marked == 0) {
        return table_check_off;
    }
    return marked == total ? table_check_on : table_check_mixed;
}

enum {
    kept_word_bits = 32,
    kept_words = table_sort_cap / kept_word_bits
};

_Static_assert(table_sort_cap % kept_word_bits == 0, "kept_words covers table_sort_cap");

static void empty_by_row(SdkNode grid, uint32_t row) {
    sdk_list_pick(grid, grid, table_data_grid_selection, key_ref(grid, row));
    sdk_history_quiet(grid);
    table_select(grid, row, true);
}

static void set_shown(SdkNode grid, uint32_t total, bool chosen, bool *joined) {
    for (uint32_t index = 0; index < total; index++) {
        uint32_t row = table_data_row(grid, index);
        if (table_selected(grid, row) != chosen) {
            flip(grid, key_ref(grid, row), joined);
        }
    }
}

static bool holds_others(SdkNode grid, uint32_t full) {
    uint32_t entries = sdk_list_count(grid, table_data_grid_selection);
    for (uint32_t row = 0; row < full && entries > 0; row++) {
        entries -= table_selected(grid, row) ? 1 : 0;
    }
    return entries > 0;
}

static void keep_hidden(SdkNode grid, uint32_t total, uint32_t full, bool *joined) {
    uint32_t kept[kept_words] = {0};
    for (uint32_t row = 0; row < full; row++) {
        if (table_selected(grid, row)) {
            kept[row / kept_word_bits] |= 1u << (row % kept_word_bits);
        }
    }
    for (uint32_t index = 0; index < total; index++) {
        uint32_t row = table_data_row(grid, index);
        kept[row / kept_word_bits] &= ~(1u << (row % kept_word_bits));
    }
    empty_list(grid, joined);
    for (uint32_t row = 0; row < full; row++) {
        if ((kept[row / kept_word_bits] & (1u << (row % kept_word_bits))) != 0) {
            flip(grid, key_ref(grid, row), joined);
        }
    }
}

static void choose_every(SdkNode grid, uint32_t total, uint32_t full, bool hides) {
    bool joined = false;
    if (!hides && holds_others(grid, full)) {
        empty_list(grid, &joined);
    }
    set_shown(grid, total, true, &joined);
}

static void clear_every(SdkNode grid, uint32_t total, uint32_t full, bool hides) {
    bool joined = false;
    if (!hides) {
        empty_list(grid, &joined);
    } else if (holds_others(grid, full)) {
        keep_hidden(grid, total, full, &joined);
    } else {
        set_shown(grid, total, false, &joined);
    }
}

void table_select_every(SdkNode grid, bool chosen) {
    uint32_t total = table_row_count(grid);
    uint32_t full = sdk_list_count(grid, table_data_grid_rows);
    bool hides = full <= table_sort_cap && total < full;
    if (total == 0) {
        return;
    }
    if (chosen) {
        choose_every(grid, total, full, hides);
    } else if (total > table_sort_cap) {
        empty_by_row(grid, table_data_row(grid, 0));
    } else {
        clear_every(grid, total, full, hides);
    }
}
