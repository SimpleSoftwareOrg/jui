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

void table_select(SdkNode grid, uint32_t row, bool toggles) {
    if (toggles) {
        sdk_list_flip(grid, grid, table_data_grid_selection, key_ref(grid, row));
    } else {
        sdk_list_pick(grid, grid, table_data_grid_selection, key_ref(grid, row));
    }
}

static void add_row(SdkNode grid, uint32_t index) {
    uint32_t row = table_data_row(grid, index);
    if (!table_selected(grid, row)) {
        table_select(grid, row, true);
    }
}

void table_select_range(SdkNode grid, uint32_t anchor, uint32_t cursor) {
    uint32_t low = table_less(anchor, cursor);
    uint32_t high = table_more(anchor, cursor);
    table_select(grid, table_data_row(grid, anchor), false);
    for (uint32_t index = low; index <= high && index < table_row_count(grid); index++) {
        add_row(grid, index);
    }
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

void table_select_every(SdkNode grid, bool chosen) {
    uint32_t total = table_row_count(grid);
    if (total == 0) {
        return;
    }
    uint32_t first = table_data_row(grid, 0);
    if (chosen) {
        table_select_range(grid, 0, total - 1);
        return;
    }
    table_select(grid, first, false);
    table_select(grid, first, true);
}
