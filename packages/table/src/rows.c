#include "parts.h"

enum {
    first_mask = 16777215,
    cursor_shift = 24,
    cursor_mask = 255,
    scroll_back_shift = 16
};

uint32_t table_row_count(SdkNode grid) {
    return sdk_list_count(grid, table_data_grid_rows);
}

uint32_t table_first_row(SdkNode grid) {
    return sdk_state(grid) & first_mask;
}

uint32_t table_cursor_row(SdkNode grid) {
    return table_first_row(grid) + (sdk_state(grid) >> cursor_shift & cursor_mask);
}

static uint32_t view_rows(SdkNode grid) {
    uint32_t line = table_row_height();
    uint32_t height = sdk_height(sdk_child_size(grid));
    return table_more(height > line ? (height - line) / line : 1, 1);
}

static uint32_t last_first(SdkNode grid) {
    uint32_t count = table_row_count(grid);
    uint32_t view = view_rows(grid);
    return count > view ? count - view : 0;
}

static void keep(SdkNode grid, uint32_t first, uint32_t cursor) {
    uint32_t top = table_less(first, last_first(grid));
    uint32_t offset = cursor > top ? table_less(cursor - top, cursor_mask) : 0;
    sdk_set_state(grid, (top & first_mask) | offset << cursor_shift);
}

static void move_cursor(SdkNode grid, uint32_t cursor) {
    uint32_t count = table_row_count(grid);
    uint32_t row = count > 0 ? table_less(cursor, count - 1) : 0;
    uint32_t first = table_first_row(grid);
    uint32_t view = view_rows(grid);
    if (row < first) {
        first = row;
    } else if (row >= first + view) {
        first = row + 1 - view;
    }
    keep(grid, first, row);
}

static uint32_t stepped(uint32_t row, uint32_t step, bool back) {
    if (back) {
        return row > step ? row - step : 0;
    }
    return row + step;
}

static uint32_t key_step(SdkNode grid, uint32_t key) {
    switch (key) {
    case sdk_key_up:
    case sdk_key_down: return 1;
    case sdk_key_page_up:
    case sdk_key_page_down: return view_rows(grid);
    case sdk_key_home:
    case sdk_key_end: return table_row_count(grid);
    default: return 0;
    }
}

static bool key_target(SdkNode grid, uint32_t key, uint32_t *target) {
    uint32_t step = key_step(grid, key);
    bool back = key == sdk_key_up || key == sdk_key_page_up || key == sdk_key_home;
    *target = stepped(table_cursor_row(grid), step, back);
    return step > 0;
}

static uint32_t scrolled(SdkNode grid, uint32_t argument) {
    uint32_t steps = table_more((argument & sdk_pack_mask) / table_row_height(), 1);
    uint32_t first = stepped(table_first_row(grid), steps, (argument >> scroll_back_shift) != 0);
    uint32_t before = sdk_state(grid);
    keep(grid, first, table_cursor_row(grid));
    return sdk_state(grid) != before ? 1 : 0;
}

uint32_t table_grid_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_scroll) {
        return scrolled(node, argument);
    }
    if (kind == sdk_event_press) {
        move_cursor(node, table_first_row(node) + sdk_top(argument) / table_row_height());
        return 1;
    }
    uint32_t target = 0;
    if (kind != sdk_event_key || !key_target(node, argument, &target)) {
        return 0;
    }
    move_cursor(node, target);
    return 1;
}
