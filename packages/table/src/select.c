#include "parts.h"

void table_report_view(SdkNode grid, uint32_t first, uint32_t count) {
    sdk_visible_range(grid, table_data_grid_rows, first, count);
}

bool table_shift_held(void) {
    return (sdk_modifiers() & sdk_modifier_shift) != 0;
}

static uint32_t key_ref(SdkNode grid, uint32_t row) {
    sdk_row_key(grid, table_data_grid_row_key);
    return sdk_row_field(grid, table_data_grid_rows, row);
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
