#include "parts.h"

uint32_t table_pin_of(SdkNode column) {
    uint32_t pin = (uint32_t)sdk_number(column, table_data_column_pinned);
    bool edge = pin == table_data_column_pinned_start || pin == table_data_column_pinned_end;
    return edge ? pin : table_data_column_pinned_none;
}

uint32_t table_column_width(SdkNode column) {
    return sdk_width(table_column_measure(column, 0));
}

uint32_t table_lead_width(SdkNode grid) {
    bool checks = sdk_number(grid, table_data_grid_selection_mode) == table_data_grid_selection_mode_multiple;
    return checks ? table_check_column : 0;
}

uint32_t table_side_width(SdkNode grid, uint32_t pin) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        total += table_pin_of(sdk_child(grid, i)) == pin ? table_column_width(sdk_child(grid, i)) : 0;
    }
    return total;
}

static uint32_t middle_room(SdkNode grid) {
    uint32_t width = table_rows_width(grid, sdk_child_size(grid));
    uint32_t start = table_side_width(grid, table_data_column_pinned_start);
    uint32_t fixed = table_lead_width(grid) + start + table_side_width(grid, table_data_column_pinned_end);
    return width > fixed ? width - fixed : 0;
}

static uint32_t width_after(SdkNode grid, uint32_t skip, uint32_t *count) {
    uint32_t total = 0;
    *count = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        bool middle = table_pin_of(column) == table_data_column_pinned_none;
        total += middle && *count >= skip ? table_column_width(column) : 0;
        *count += middle ? 1 : 0;
    }
    return total;
}

uint32_t table_skip_limit(SdkNode grid) {
    uint32_t room = middle_room(grid);
    uint32_t count = 0;
    uint32_t skip = 0;
    while (skip < table_skip_cap && width_after(grid, skip, &count) > room && skip + 1 < count) {
        skip++;
    }
    return skip;
}

uint32_t table_middle_width(SdkNode grid, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_pin_of(column) != table_data_column_pinned_none) {
            continue;
        }
        if (seen == index) {
            return table_column_width(column);
        }
        seen++;
    }
    return 0;
}
