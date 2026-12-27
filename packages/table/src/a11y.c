#include "parts.h"

enum {
    kept_for_others = 32,
    header_rows = 1
};

typedef struct {
    uint32_t shown;
    uint32_t first;
    uint32_t end;
    uint32_t columns;
    uint32_t line;
    bool whole;
} Told;

static Told told;
static uint32_t columns;

void table_a11y_plan(uint32_t shown, uint32_t line) {
    told = (Told){shown, 0, 0, columns, line, false};
    columns = 0;
}

void table_a11y_column(void) {
    columns++;
}

static void choose_rows(SdkNode grid, uint32_t entry) {
    uint32_t used = entry + told.shown + kept_for_others;
    uint32_t room = used < sdk_a11y_row_cap ? sdk_a11y_row_cap - used : 0;
    uint32_t whole = table_less(told.columns > 0 ? room / told.columns : 0, told.shown);
    uint32_t top = table_first_row(grid);
    uint32_t cursor = table_cursor_row(grid);
    uint32_t before = cursor > top + whole / table_halves ? cursor - top - whole / table_halves : 0;
    uint32_t reader = sdk_a11y_row_from(grid);
    if (reader > 0) {
        before = reader > top + header_rows + 1 ? reader - header_rows - 1 - top : 0;
    }
    told.first = top + table_less(before, told.shown - whole);
    told.end = told.first + whole;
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
    if (entry == sdk_node_none) {
        return;
    }
    if (index == table_first_row(grid)) {
        choose_rows(grid, entry);
    }
    told.whole = index >= told.first && index < told.end;
    sdk_a11y_row_box(entry, point, sdk_size(sdk_width(size), told.line));
    sdk_a11y_row_position(entry, sdk_axis_vertical, index + header_rows + 1, table_row_count(grid) + header_rows);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, 0, sdk_child_count(grid));
    uint32_t flags = (table_selected(grid, row) ? sdk_a11y_selected : 0) | (told.whole ? 0 : sdk_a11y_hidden);
    sdk_a11y_row_state(entry, flags | (index == table_cursor_row(grid) ? sdk_a11y_active : 0));
}

uint32_t table_cell_a11y(SdkNode grid, uint32_t row, SdkNode column, SdkPoint point) {
    uint32_t index = told.whole ? column_index(grid, column) : 0;
    uint32_t entry = told.whole ? sdk_a11y_row(grid, row, index + 1, sdk_role_cell) : sdk_node_none;
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, point, sdk_size(sdk_width(sdk_child_size(column)), told.line));
        sdk_a11y_row_position(entry, sdk_axis_horizontal, index + 1, sdk_child_count(grid));
    }
    return entry;
}

void table_check_a11y(SdkNode grid, uint32_t row, SdkPoint point, uint32_t check) {
    uint32_t entry = sdk_a11y_row(grid, row, 0, sdk_role_checkbox);
    if (entry == sdk_node_none) {
        return;
    }
    uint32_t flags = check == table_check_on ? sdk_a11y_checked : 0;
    sdk_a11y_row_box(entry, point, sdk_size(table_check_column, row == UINT32_MAX ? table_row_height() : told.line));
    sdk_a11y_row_text(entry, table_data_grid_select_all_label);
    sdk_a11y_row_state(entry, flags | (check == table_check_mixed ? sdk_a11y_mixed : 0) | sdk_a11y_has_checked);
}
