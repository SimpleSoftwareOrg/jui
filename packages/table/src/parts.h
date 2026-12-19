#ifndef JUI_PACKAGES_TABLE_SRC_PARTS_H
#define JUI_PACKAGES_TABLE_SRC_PARTS_H

#include "catalog.h"
#include "packages/table/table.h"

enum {
    table_halves = 2,
    table_hidden = 65535,
    table_check_column = 40,
    table_label_width = 120,
    table_sort_none = 0,
    table_sort_up = 1,
    table_sort_down = 2,
    table_sort_states = 3,
    table_filter_contains = 0,
    table_filter_equal = 1,
    table_filter_at_least = 2,
    table_filter_at_most = 3,
    table_triangle_corners = 3
};

uint32_t table_less(uint32_t first, uint32_t second);
uint32_t table_more(uint32_t first, uint32_t second);
uint32_t table_centered(uint32_t outer, uint32_t inner);
uint32_t table_fill(SdkSize max, uint32_t fallback);
void table_hide_from(SdkNode node, uint32_t first);
uint32_t table_row_height(void);

uint32_t table_row_count(SdkNode grid);
uint32_t table_first_row(SdkNode grid);
uint32_t table_cursor_row(SdkNode grid);
uint32_t table_states(SdkNode node);
void table_triangle(SdkPoint centre, uint32_t half, bool upward, uint32_t colour);
uint32_t table_grid_event(SdkNode node, uint32_t kind, uint32_t argument);
void table_draw_cell(SdkNode grid, uint32_t row, SdkNode column, SdkPoint point);
void table_report_view(SdkNode grid, uint32_t first, uint32_t count);
void table_write_sort(SdkNode column, uint32_t state);

SdkSize table_grid_measure(SdkNode node, SdkSize max);
void table_grid_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize table_column_measure(SdkNode node, SdkSize max);
void table_column_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t table_column_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize table_pager_measure(SdkNode node, SdkSize max);
void table_pager_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t table_pager_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize table_details_measure(SdkNode node, SdkSize max);
void table_details_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize table_item_measure(SdkNode node, SdkSize max);
void table_item_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize table_figure_measure(SdkNode node, SdkSize max);
void table_figure_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif
