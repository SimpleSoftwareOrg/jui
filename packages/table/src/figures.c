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

static void size_column(SdkNode grid, SdkNode column, uint32_t first, uint32_t last) {
    uint32_t shape = table_figure_shape(column);
    for (uint32_t row = first; row < last; row++) {
        shape = wider(shape, shape_of(sdk_number_wide(grid, table_row_ref(grid, row, column))));
    }
    table_set_figure_shape(column, shape);
}

void table_size_figures(SdkNode grid) {
    if (table_figures_known(grid)) {
        return;
    }
    uint32_t total = sdk_list_count(grid, table_data_grid_rows);
    uint32_t first = total <= table_sort_cap ? 0 : table_first_row(grid);
    uint32_t last = total <= table_sort_cap ? total : first + table_less(total > first ? total - first : 0, table_content_window);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_free_column(column) && table_holds_figures(column)) {
            size_column(grid, column, first, last);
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
