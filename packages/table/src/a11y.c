#include "parts.h"

enum {
    a11y_budget = 60,
    header_rows = 1
};

static uint32_t cells_allowed;
static uint32_t cells_given;

void table_a11y_plan(uint32_t shown) {
    cells_allowed = shown > 0 && a11y_budget > shown ? (a11y_budget - shown) / shown : 0;
}

static uint32_t column_index(SdkNode grid, SdkNode column) {
    uint32_t index = 0;
    while (index < sdk_child_count(grid) && sdk_child(grid, index) != column) {
        index++;
    }
    return index;
}

void table_row_a11y(SdkNode grid, SdkPoint point, SdkSize size, uint32_t index) {
    uint32_t row = table_data_row(grid, index);
    uint32_t entry = sdk_a11y_row(grid, row, 0, sdk_role_row);
    cells_given = 0;
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, point, sdk_size(sdk_width(size), table_row_height()));
    sdk_a11y_row_position(entry, sdk_axis_vertical, index + header_rows + 1, table_row_count(grid) + header_rows);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, 0, sdk_child_count(grid));
    uint32_t flags = table_selected(grid, row) ? sdk_a11y_selected : 0;
    sdk_a11y_row_state(entry, flags | (index == table_cursor_row(grid) ? sdk_a11y_active : 0));
}

void table_cell_a11y(SdkNode grid, uint32_t row, SdkNode column, SdkPoint point) {
    uint32_t index = column_index(grid, column);
    uint32_t entry = cells_given < cells_allowed ? sdk_a11y_row(grid, row, index + 1, sdk_role_cell) : sdk_node_none;
    if (entry == sdk_node_none) {
        return;
    }
    cells_given++;
    sdk_a11y_row_box(entry, point, sdk_size(table_column_width(column), table_row_height()));
    sdk_a11y_row_position(entry, sdk_axis_horizontal, index + 1, sdk_child_count(grid));
    table_cell_name(grid, row, column, entry);
}

void table_check_a11y(SdkNode grid, uint32_t row, SdkPoint point, uint32_t check) {
    uint32_t entry = sdk_a11y_row(grid, row, 0, sdk_role_checkbox);
    if (entry == sdk_node_none) {
        return;
    }
    uint32_t flags = check == table_check_on ? sdk_a11y_checked : 0;
    sdk_a11y_row_box(entry, point, sdk_size(table_check_column, table_row_height()));
    sdk_a11y_row_text(entry, table_data_grid_select_all_label);
    sdk_a11y_row_state(entry, flags | (check == table_check_mixed ? sdk_a11y_mixed : 0) | sdk_a11y_has_checked);
}
