#include "parts.h"

void table_draw_cell(SdkNode grid, uint32_t row, SdkNode column, SdkPoint point) {
    sdk_row_key(column, table_data_column_field);
    uint32_t field = sdk_row_field(grid, table_data_grid_rows, row);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t top = sdk_top(point) + table_centered(table_row_height(), sdk_token(sdk_token_line_height_body));
    sdk_text_draw(grid, field, sdk_point(sdk_left(point) + padding, top), sdk_style_body);
}

void table_report_view(SdkNode grid, uint32_t first, uint32_t count) {
    (void)grid;
    (void)first;
    (void)count;
}

void table_write_sort(SdkNode column, uint32_t state) {
    (void)column;
    (void)state;
}
