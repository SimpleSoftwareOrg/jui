#include "parts.h"

enum {
    body_window = 48
};

typedef struct {
    uint32_t row;
    bool header;
    uint32_t skip;
    uint32_t stop;
    uint32_t first;
} RowPick;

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
    uint32_t sides = table_side_width(node, table_data_column_pinned_start) + table_side_width(node, table_data_column_pinned_end);
    uint32_t columns = table_lead_width(node) + sides + table_side_width(node, table_data_column_pinned_none);
    uint32_t height = table_row_height() * (1 + shown_rows(node, max));
    return sdk_size(table_fill(max, columns), height);
}

static void put_column(SdkNode grid, SdkNode column, SdkPoint point, RowPick pick) {
    if (pick.header) {
        sdk_place(column, point, sdk_size(table_column_width(column), table_row_height()));
    } else {
        table_draw_cell(grid, pick.row, column, point);
    }
}

static void hide_column(SdkNode column, RowPick pick) {
    if (pick.header) {
        sdk_place(column, sdk_point(table_hidden, table_hidden), 0);
    }
}

static bool column_fits(RowPick *pick, uint32_t *seen, uint32_t left, uint32_t width) {
    bool fits = *seen >= pick->skip && (left + width <= pick->stop || left == pick->first);
    pick->stop = fits || *seen < pick->skip ? pick->stop : 0;
    *seen += 1;
    return fits;
}

static uint32_t walk_side(SdkNode grid, uint32_t pin, SdkPoint point, RowPick pick) {
    uint32_t left = sdk_left(point);
    uint32_t seen = 0;
    pick.first = left;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_pin_of(column) != pin) {
            continue;
        }
        uint32_t width = table_column_width(column);
        bool fits = column_fits(&pick, &seen, left, width);
        if (fits) {
            put_column(grid, column, sdk_point(left, sdk_top(point)), pick);
        } else {
            hide_column(column, pick);
        }
        left += fits ? width : 0;
    }
    return left;
}

static uint32_t tail_left(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t tail = table_side_width(grid, table_data_column_pinned_end);
    return right > tail ? right - tail : sdk_left(point);
}

static void walk_row(SdkNode grid, SdkPoint point, SdkSize size, RowPick pick) {
    uint32_t top = sdk_top(point);
    uint32_t tail = tail_left(grid, point, size);
    RowPick fixed = {pick.row, pick.header, 0, UINT32_MAX, 0};
    RowPick slid = {pick.row, pick.header, table_column_skip(grid), tail, 0};
    uint32_t middle = walk_side(grid, table_data_column_pinned_start, sdk_point(sdk_left(point) + table_lead_width(grid), top), fixed);
    uint32_t end = walk_side(grid, table_data_column_pinned_none, sdk_point(middle, top), slid);
    (void)walk_side(grid, table_data_column_pinned_end, sdk_point(table_more(end, tail), top), fixed);
}

static void paint_edges(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t skip = table_column_skip(grid);
    uint32_t start = sdk_left(point) + table_lead_width(grid) + table_side_width(grid, table_data_column_pinned_start);
    if (skip > 0) {
        sdk_rect(sdk_point(start, sdk_top(point)), sdk_size(thin, sdk_height(size)), sdk_box_divider);
    }
    if (skip < table_skip_limit(grid)) {
        sdk_rect(sdk_point(tail_left(grid, point, size), sdk_top(point)), sdk_size(thin, sdk_height(size)), sdk_box_divider);
    }
}

static void paint_check(SdkNode grid, SdkPoint point, bool selected) {
    if (table_lead_width(grid) == 0) {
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
    walk_row(grid, point, size, (RowPick){row, false, 0, 0, 0});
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
    walk_row(node, point, size, (RowPick){0, true, 0, 0, 0});
    paint_rows(node, point, size);
    paint_edges(node, point, size);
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
    if (sdk_left(point) < table_hidden) {
        sdk_focus(node, point, size);
    }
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
