#include "parts.h"

enum {
    pinned_none = 1,
    pinned_start = 2,
    pinned_end = 3,
    body_window = 48
};

typedef struct {
    uint32_t row;
    bool header;
} RowPick;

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
    table_build_view(node);
    uint32_t columns = lead_width(node) + side_width(node, pinned_start) + side_width(node, pinned_none) + side_width(node, pinned_end);
    uint32_t height = table_row_height() * (1 + shown_rows(node, max));
    return sdk_size(table_fill(max, columns), height);
}

static uint32_t walk_side(SdkNode grid, uint32_t pin, SdkPoint point, RowPick pick) {
    uint32_t left = sdk_left(point);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (pin_of(column) != pin) {
            continue;
        }
        if (pick.header) {
            sdk_place(column, sdk_point(left, sdk_top(point)), sdk_size(column_width(column), table_row_height()));
        } else {
            table_draw_cell(grid, pick.row, column, sdk_point(left, sdk_top(point)));
        }
        left += column_width(column);
    }
    return left;
}

static void walk_row(SdkNode grid, SdkPoint point, SdkSize size, RowPick pick) {
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t tail = side_width(grid, pinned_end);
    SdkPoint start = sdk_point(sdk_left(point) + lead_width(grid), sdk_top(point));
    SdkPoint middle = sdk_point(walk_side(grid, pinned_start, start, pick), sdk_top(point));
    (void)walk_side(grid, pinned_none, middle, pick);
    (void)walk_side(grid, pinned_end, sdk_point(right > tail ? right - tail : sdk_left(point), sdk_top(point)), pick);
}

static void paint_check(SdkNode grid, SdkPoint point, bool selected) {
    if (lead_width(grid) == 0) {
        return;
    }
    uint32_t line = table_row_height();
    uint32_t mark = sdk_token(sdk_token_check_size);
    SdkPoint box = sdk_point(sdk_left(point) + table_centered(table_check_column, mark), sdk_top(point) + table_centered(line, mark));
    sdk_rect(box, sdk_size(mark, mark), selected ? sdk_box_check_on : sdk_box_check_off);
}

static void paint_row(SdkNode grid, SdkPoint point, SdkSize size, uint32_t index) {
    uint32_t line = table_row_height();
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t row = table_data_row(grid, index);
    bool selected = table_selected(grid, row);
    if (selected) {
        sdk_rect(point, sdk_size(sdk_width(size), line), sdk_box_selection);
    }
    paint_check(grid, point, selected);
    walk_row(grid, point, size, (RowPick){row, false});
    sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + line - thin), sdk_size(sdk_width(size), thin), sdk_box_divider);
    if (index == table_cursor_row(grid) && sdk_focus_visible(grid) != 0) {
        sdk_rect(point, sdk_size(sdk_width(size), line), sdk_box_focus_ring);
    }
}

static void paint_rows(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t line = table_row_height();
    uint32_t view = sdk_height(size) > line ? (sdk_height(size) - line) / line : 0;
    uint32_t first = table_first_row(grid);
    uint32_t count = table_row_count(grid);
    uint32_t shown = count > first ? table_less(view, count - first) : 0;
    SdkPoint body = sdk_point(sdk_left(point), sdk_top(point) + line);
    for (uint32_t i = 0; i < shown; i++) {
        paint_row(grid, sdk_point(sdk_left(point), sdk_top(body) + line * i), size, first + i);
    }
    if (view > 0) {
        sdk_focus(grid, body, sdk_size(sdk_width(size), line * view));
    }
    table_report_view(grid, first, shown);
}

void table_grid_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t line = table_row_height();
    table_build_view(node);
    sdk_rect(point, size, sdk_box_card);
    sdk_clip(node, point, size);
    sdk_rect(point, sdk_size(sdk_width(size), line), sdk_box_placeholder);
    paint_check(node, point, false);
    walk_row(node, point, size, (RowPick){0, true});
    paint_rows(node, point, size);
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
    sdk_a11y_state(node, 0, sdk_slot_count);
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
    uint32_t half = sdk_token(sdk_token_icon_size) / (table_halves * table_halves);
    uint32_t centre = sdk_left(point) + sdk_width(size) - table_less(sdk_width(size), padding + half);
    SdkPoint middle = sdk_point(centre, sdk_top(point) + sdk_height(size) / table_halves);
    table_triangle(middle, half, table_sort_mark(node) == table_sort_up, sdk_token(sdk_token_color_primary));
}

void table_column_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    sdk_rect(point, size, sdk_box_button_borderless | table_states(node) << sdk_variant_shift);
    SdkPoint text = sdk_point(sdk_left(point) + padding, sdk_top(point) + table_centered(sdk_height(size), line));
    sdk_text_draw(node, table_data_column_title, text, sdk_style_strong);
    if (table_sort_mark(node) != table_sort_none) {
        paint_sort(node, point, size);
    }
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_button, table_data_column_title);
}

uint32_t table_column_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    if (kind == sdk_event_press) {
        return 1;
    }
    if (!key && (kind != sdk_event_release || argument == 0)) {
        return 0;
    }
    uint32_t next = (table_sort_mark(node) + 1) % table_sort_states;
    sdk_set_state(node, next);
    table_write_sort(node, next);
    return 1;
}
