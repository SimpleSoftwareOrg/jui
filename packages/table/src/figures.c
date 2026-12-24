#include "parts.h"

enum {
    decimal_base = 10,
    digits_mask = 15,
    minus_bit = 16
};

static uint32_t shape_of(int64_t number) {
    uint64_t rest = number < 0 ? 0u - (uint64_t)number : (uint64_t)number;
    uint32_t digits = 0;
    while (rest >= decimal_base) {
        rest /= decimal_base;
        digits++;
    }
    return digits | (number < 0 ? (uint32_t)minus_bit : 0);
}

static uint32_t wider(uint32_t left, uint32_t right) {
    return table_more(left & digits_mask, right & digits_mask) | ((left | right) & minus_bit);
}

static uint32_t shape_at(SdkNode grid, SdkNode column, uint32_t row) {
    return shape_of(sdk_number_wide(grid, table_row_ref(grid, row, column)));
}

static void size_column(SdkNode grid, SdkNode column, bool all) {
    uint32_t first = table_first_row(grid);
    uint32_t count = table_row_count(grid);
    uint32_t last = first + table_less(count > first ? count - first : 0, table_content_window);
    uint32_t total = all ? sdk_list_count(grid, table_data_grid_rows) : 0;
    uint32_t shape = table_figure_shape(column);
    for (uint32_t row = 0; row < total; row++) {
        shape = wider(shape, shape_at(grid, column, row));
    }
    for (uint32_t index = all ? last : first; index < last; index++) {
        shape = wider(shape, shape_at(grid, column, table_data_row(grid, index)));
    }
    table_set_figure_shape(column, shape);
}

void table_size_figures(SdkNode grid) {
    uint32_t total = sdk_list_count(grid, table_data_grid_rows);
    bool all = table_sized_rows(grid, total) != total && total <= table_sort_cap;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_holds_figures(column)) {
            size_column(grid, column, all);
        }
    }
}

uint32_t table_figure_width(SdkNode grid, SdkNode column) {
    uint32_t shape = table_figure_shape(column);
    int64_t number = 1;
    for (uint32_t i = 0; i < (shape & digits_mask); i++) {
        number *= decimal_base;
    }
    uint32_t text = table_figure_text((shape & minus_bit) != 0 ? -number : number, table_type(column));
    return sdk_width(sdk_text_size(grid, text, sdk_style_body, 0)) + sdk_token(sdk_token_control_padding) * (table_halves + 1);
}
