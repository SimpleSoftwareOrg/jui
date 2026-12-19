#include "parts.h"

enum {
    pinned_none = 1,
    pinned_start = 2,
    pinned_end = 3,
    body_window = 48
};

static uint32_t pin_of(SdkNode column) {
    uint32_t pin = (uint32_t)sdk_number(column, table_data_column_pinned);
    return pin == pinned_start || pin == pinned_end ? pin : pinned_none;
}

static uint32_t column_width(SdkNode column) {
    return sdk_width(sdk_child_size(column));
}

static uint32_t lead_width(SdkNode grid) {
    bool checks = sdk_number(grid, table_data_grid_selection_mode) == table_data_grid_selection_mode_multiple;
    return checks ? table_check_column : 0;
}

static uint32_t side_width(SdkNode grid, uint32_t pin) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        total += pin_of(sdk_child(grid, i)) == pin ? column_width(sdk_child(grid, i)) : 0;
    }
    return total;
}

static uint32_t shown_rows(SdkNode grid, SdkSize max) {
    uint32_t rows = table_less(table_row_count(grid), body_window);
    uint32_t height = sdk_height(max);
    if (height < sdk_pack_mask && height > table_row_height()) {
        rows = table_less(rows, (height - table_row_height()) / table_row_height());
    }
    return table_more(rows, 1);
}

SdkSize table_grid_measure(SdkNode node, SdkSize max) {
    uint32_t columns = lead_width(node) + side_width(node, pinned_start) + side_width(node, pinned_none) + side_width(node, pinned_end);
    uint32_t height = table_row_height() * (1 + shown_rows(node, max));
    return sdk_size(table_fill(max, columns), height);
}

static uint32_t walk_side(SdkNode grid, uint32_t pin, SdkPoint point, uint32_t row) {
    uint32_t left = sdk_left(point);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (pin_of(column) != pin) {
            continue;
        }
        if (row == table_hidden) {
            sdk_place(column, sdk_point(left, sdk_top(point)), sdk_size(column_width(column), table_row_height()));
        } else {
            table_draw_cell(grid, row, column, sdk_point(left, sdk_top(point)));
        }
        left += column_width(column);
    }
    return left;
}

static void walk_row(SdkNode grid, SdkPoint point, SdkSize size, uint32_t row) {
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t tail = side_width(grid, pinned_end);
    SdkPoint start = sdk_point(sdk_left(point) + lead_width(grid), sdk_top(point));
    SdkPoint middle = sdk_point(walk_side(grid, pinned_start, start, row), sdk_top(point));
    (void)walk_side(grid, pinned_none, middle, row);
    (void)walk_side(grid, pinned_end, sdk_point(right > tail ? right - tail : sdk_left(point), sdk_top(point)), row);
}

static void paint_rows(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t line = table_row_height();
    uint32_t rows = sdk_height(size) > line ? (sdk_height(size) - line) / line : 0;
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    for (uint32_t row = 0; row < rows; row++) {
        uint32_t top = sdk_top(point) + line * (row + 1);
        if (row < table_row_count(grid)) {
            walk_row(grid, sdk_point(sdk_left(point), top), size, row);
        }
        sdk_rect(sdk_point(sdk_left(point), top + line - thin), sdk_size(sdk_width(size), thin), sdk_box_divider);
    }
    table_report_view(grid, 0, rows);
}

void table_grid_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t line = table_row_height();
    sdk_rect(point, size, sdk_box_card);
    sdk_clip(node, point, size);
    sdk_rect(point, sdk_size(sdk_width(size), line), sdk_box_placeholder);
    if (lead_width(node) > 0) {
        uint32_t mark = sdk_token(sdk_token_check_size);
        SdkPoint box = sdk_point(sdk_left(point) + table_centered(table_check_column, mark), sdk_top(point) + table_centered(line, mark));
        sdk_rect(box, sdk_size(mark, mark), sdk_box_check_off);
    }
    walk_row(node, point, size, table_hidden);
    paint_rows(node, point, size);
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
}

SdkSize table_column_measure(SdkNode node, SdkSize max) {
    int32_t width = sdk_number(node, table_data_column_width);
    SdkSize title = sdk_text_size(node, table_data_column_title, sdk_style_strong, 0);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t natural = sdk_width(title) + padding * (table_halves + 1);
    (void)max;
    return sdk_size(width > 0 ? (uint32_t)width : natural, table_row_height());
}

static void paint_sort(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t mark = sdk_token(sdk_token_icon_size) / table_halves;
    uint32_t thick = table_more(mark / table_mark_parts * table_halves, table_halves);
    uint32_t left = sdk_left(point) + sdk_width(size) - table_less(sdk_width(size), padding + mark);
    uint32_t middle = sdk_top(point) + sdk_height(size) / table_halves;
    uint32_t top = sdk_state(node) == table_sort_up ? middle - mark / table_halves : middle + mark / table_halves - thick;
    sdk_rect(sdk_point(left, top), sdk_size(mark, thick), sdk_box_button_primary);
}

void table_column_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t state = sdk_focused(node) != 0 ? sdk_variant_focused : 0;
    sdk_rect(point, size, sdk_box_button_borderless | state << sdk_variant_shift);
    SdkPoint text = sdk_point(sdk_left(point) + padding, sdk_top(point) + table_centered(sdk_height(size), line));
    sdk_text_draw(node, table_data_column_title, text, sdk_style_strong);
    if (sdk_state(node) != table_sort_none) {
        paint_sort(node, point, size);
    }
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_button, table_data_column_title);
}

uint32_t table_column_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    if (kind != sdk_event_press && !key) {
        return 0;
    }
    uint32_t next = (sdk_state(node) + 1) % table_sort_states;
    sdk_set_state(node, next);
    table_write_sort(node, next);
    return 1;
}
