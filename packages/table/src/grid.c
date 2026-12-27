#include "parts.h"

enum {
    body_window = 48,
    edge_width = 600
};

typedef struct {
    uint32_t row;
    uint32_t skip;
    uint32_t room;
} RowPick;

static const uint32_t header_row = UINT32_MAX;
static const uint32_t press_row = 0x80000000u;
static const uint32_t whole_row = 0x40000000u;
static const uint32_t no_row = 0x3FFFFFFFu;
static const char word_ascending[] = "ascending";
static const char word_descending[] = "descending";
static const char word_no_rows[] = "No rows";
static const char word_stuck[] = "More than 256 rows: not sorted or filtered";
_Static_assert(table_sort_cap == 256, "word_stuck names table_sort_cap");

uint32_t table_rows_height(SdkNode grid, SdkSize size) {
    uint32_t below = (table_noted(grid) ? table_row_height() : 0) + (table_skip_limit(grid) > 0 ? sdk_scroll_room() : 0);
    return sdk_height(size) > below ? sdk_height(size) - below : 0;
}

static uint32_t shown_rows(SdkNode grid, SdkSize max) {
    uint32_t rows = table_less(table_row_count(grid), body_window);
    uint32_t height = sdk_height(max);
    if (height < sdk_pack_mask && height > table_row_height()) {
        rows = table_less(rows, (height - table_row_height()) / table_row_height());
    }
    return table_more(rows, 1);
}

static bool rows_beyond(SdkNode grid, uint32_t height) {
    return table_row_count(grid) > height / table_row_height() - 1;
}

static uint32_t bar_room(SdkNode grid, SdkSize size) {
    uint32_t room = sdk_scroll_room();
    uint32_t height = sdk_height(size);
    bool near_full = height > room && rows_beyond(grid, height - room);
    return rows_beyond(grid, height) || (near_full && table_columns_width(grid) > sdk_width(size)) ? room : 0;
}

uint32_t table_rows_width(SdkNode grid, SdkSize size) {
    uint32_t width = sdk_width(size);
    uint32_t bar = bar_room(grid, size);
    return width < sdk_pack_mask && width > bar ? width - bar : width;
}

bool table_free_column(SdkNode column) {
    return sdk_number(column, table_data_column_width) <= 0 && table_resized_width(column) == 0;
}

static uint32_t free_count(SdkNode grid) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        count += table_free_column(sdk_child(grid, i)) ? 1 : 0;
    }
    return count;
}

static void spread_spare(SdkNode grid, uint32_t room) {
    uint32_t total = table_columns_width(grid);
    uint32_t count = free_count(grid);
    if (room >= sdk_pack_mask || total >= room || count == 0) {
        return;
    }
    uint32_t share = (room - total) / count;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_free_column(column)) {
            table_widen(column, table_column_width(column) + share);
        }
    }
}

static uint32_t content_of(SdkNode grid, SdkNode column) {
    if (!table_free_column(column)) {
        return 0;
    }
    return table_holds_figures(column) ? table_figure_width(grid, column) : table_kept_width(column);
}

static void measure_columns(SdkNode grid, uint32_t room) {
    table_size_columns(grid);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        table_set_content(column, content_of(grid, column));
    }
    table_fit_columns(grid, room);
    spread_spare(grid, room);
    table_weigh_pins(grid);
}

void table_grid_constrain(SdkNode node, SdkSize max) {
    if (sdk_width(max) < edge_width) {
        sdk_edge(node);
    }
    sdk_scroller(node, sdk_axis_vertical);
    sdk_scroller(node, sdk_axis_horizontal);
}

SdkSize table_grid_measure(SdkNode node, SdkSize max) {
    table_build_view(node);
    SdkSize rows = sdk_size(sdk_width(max), table_row_height() * (1 + shown_rows(node, max)));
    uint32_t width = table_rows_width(node, rows);
    measure_columns(node, width);
    uint32_t height = sdk_height(rows) + (table_columns_width(node) > width ? sdk_scroll_room() : 0);
    return sdk_size(table_fill(max, table_columns_width(node) + bar_room(node, rows)), table_less(height, sdk_height(max)));
}

static bool column_shown(SdkPoint point) {
    return sdk_left(point) < table_hidden;
}

static TableSide whole_side;

static void show_whole(SdkNode grid, SdkNode column, SdkPoint point, uint32_t row) {
    uint32_t named = sdk_mark(column);
    if (named != 0 && column_shown(point) && named == table_cell_name(grid, row, column)) {
        table_draw_whole(&whole_side, row, column, point);
    } else if (named != 0) {
        sdk_set_mark(column, 0);
    }
}

static uint32_t picked_width(SdkNode column, const RowPick *pick) {
    return table_less(table_column_width(column), pick->room);
}

static void show_column(SdkNode grid, SdkNode column, SdkPoint point, const RowPick *pick) {
    uint32_t row = pick->row;
    bool shown = column_shown(point);
    if (row == header_row) {
        if (shown) {
            table_a11y_column();
        }
        sdk_place(column, point, shown ? sdk_size(picked_width(column, pick), table_row_height()) : 0);
    } else if ((row & press_row) != 0) {
        uint32_t place = row & ~press_row;
        bool pressed = place >= sdk_left(point) && place < sdk_left(point) + picked_width(column, pick);
        sdk_set_mark(column, pressed && table_holds_figures(column) ? table_cell_name(grid, table_data_row(grid, table_cursor_row(grid)), column) : 0);
    } else if ((row & whole_row) != 0) {
        show_whole(grid, column, point, row & ~whole_row);
    } else if (shown) {
        table_draw_cell(grid, row, column, point);
    }
}

static uint32_t walk_side(SdkNode grid, uint32_t pin, SdkPoint point, RowPick pick) {
    uint32_t start = sdk_left(point);
    uint32_t left = start;
    uint32_t seen = 0;
    bool open = true;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_pin_of(column) != pin) {
            continue;
        }
        uint32_t width = table_column_width(column);
        bool fits = open && seen >= pick.skip && (left - start + width <= pick.room || left == start);
        open = fits || seen < pick.skip;
        seen++;
        show_column(grid, column, fits ? sdk_point(left, sdk_top(point)) : sdk_point(table_hidden, table_hidden), &pick);
        left += fits ? width : 0;
    }
    return left;
}

static uint32_t tail_left(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t tail = table_side_width(grid, table_data_column_pinned_end);
    return right > tail ? right - tail : sdk_left(point);
}

static void walk_row(SdkNode grid, SdkPoint point, SdkSize size, uint32_t row) {
    uint32_t top = sdk_top(point);
    uint32_t tail = tail_left(grid, point, size);
    RowPick fixed = {row, 0, UINT32_MAX};
    uint32_t middle = walk_side(grid, table_data_column_pinned_start, sdk_point(sdk_left(point) + table_lead_width(grid), top), fixed);
    RowPick slid = {row, table_column_skip(grid), tail > middle ? tail - middle : 0};
    uint32_t end = walk_side(grid, table_data_column_pinned_none, sdk_point(middle, top), slid);
    (void)walk_side(grid, table_data_column_pinned_end, sdk_point(table_more(end, tail), top), fixed);
}

void table_note_pressed(SdkNode grid, uint32_t place) {
    walk_row(grid, 0, sdk_size(table_rows_width(grid, sdk_child_size(grid)), 0), press_row | place);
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

static void paint_check(SdkNode grid, SdkPoint point, uint32_t check, uint32_t states) {
    if (table_lead_width(grid) == 0) {
        return;
    }
    uint32_t line = table_row_height();
    uint32_t mark = sdk_token(sdk_token_check_size);
    table_check_box(sdk_point(sdk_left(point) + table_centered(table_check_column, mark), sdk_top(point) + table_centered(line, mark)), check, states);
}

static uint32_t check_states(SdkNode grid, bool pointed) {
    if (!pointed || table_lead_width(grid) == 0 || sdk_left(sdk_hover_point(grid)) >= table_check_column) {
        return 0;
    }
    sdk_hover_takes(grid, 1);
    return sdk_variant_hover;
}

static bool row_pointed(SdkNode grid, uint32_t shown_row) {
    SdkPoint where = sdk_hover_point(grid);
    return where != sdk_hover_none && sdk_top(where) / table_row_height() == shown_row;
}

static void paint_edge_lines(SdkPoint point, SdkSize line, uint32_t box) {
    uint32_t thin = sdk_token(sdk_token_border_width);
    SdkSize across = sdk_size(sdk_width(line), thin);
    sdk_rect(point, across, box);
    sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + sdk_height(line) - thin), across, box);
}

static void paint_row_fill(SdkPoint point, SdkSize line, bool selected, bool pointed) {
    uint32_t hover = (uint32_t)sdk_variant_hover << sdk_variant_shift;
    if (selected) {
        sdk_rect(point, line, sdk_box_selection);
    }
    if (!selected && pointed) {
        sdk_rect(point, line, sdk_box_button_borderless | hover);
    }
}

static void paint_head_check(SdkNode grid, SdkPoint point) {
    if (table_lead_width(grid) == 0) {
        return;
    }
    uint32_t check = table_select_state(grid);
    paint_check(grid, point, check, check_states(grid, row_pointed(grid, 0)));
    table_check_a11y(grid, header_row, point, check);
}

static void paint_row(SdkNode grid, SdkPoint point, SdkSize size, uint32_t index) {
    uint32_t line = table_row_height();
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t row = table_data_row(grid, index);
    bool selected = table_selected(grid, row);
    bool pointed = row_pointed(grid, index - table_first_row(grid) + 1);
    paint_row_fill(point, sdk_size(sdk_width(size), line), selected, pointed);
    paint_check(grid, point, selected ? table_check_on : table_check_off, check_states(grid, pointed));
    table_row_a11y(grid, point, size, index);
    walk_row(grid, point, size, row);
    sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + line - thin), sdk_size(sdk_width(size), thin), sdk_box_divider);
    if (selected && pointed) {
        uint32_t hover = (uint32_t)sdk_variant_hover << sdk_variant_shift;
        paint_edge_lines(point, sdk_size(sdk_width(size), line), sdk_box_button_primary | hover);
    }
    if (index == table_cursor_row(grid) && sdk_focus_visible(grid) != 0) {
        sdk_rect(point, sdk_size(sdk_width(size), line), sdk_box_focus_ring);
    }
}

static void paint_empty(SdkNode grid, SdkPoint body, uint32_t width) {
    uint32_t slot = table_data_grid_empty_text;
    if (table_row_count(grid) > 0 || sdk_list_known(grid, table_data_grid_rows) != 1) {
        return;
    }
    if (sdk_text_length(grid, slot) == 0) {
        sdk_scratch_clear();
        table_speak_bytes(word_no_rows, sizeof word_no_rows - 1);
        slot = sdk_ref_scratch;
    }
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t top = sdk_top(body) + table_centered(table_row_height(), sdk_token(sdk_token_line_height_body));
    uint32_t room = width > padding + padding ? width - padding - padding : 0;
    sdk_text_draw(grid, slot, sdk_point(sdk_left(body) + padding, top), sdk_style_body | sdk_text_one_line | room << sdk_text_width_shift);
    sdk_a11y_description(grid, slot);
}

static void paint_note(SdkNode grid, SdkPoint point, SdkSize size) {
    if (!table_noted(grid)) {
        return;
    }
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t room = sdk_width(size) > padding ? sdk_width(size) - padding : 0;
    uint32_t top = table_centered(table_row_height(), sdk_token(sdk_token_line_height_caption));
    SdkPoint line = sdk_point(sdk_left(point), sdk_top(point) + table_rows_height(grid, size));
    sdk_rect(line, sdk_size(sdk_width(size), sdk_token(sdk_token_divider_thickness)), sdk_box_divider);
    sdk_scratch_clear();
    table_speak_bytes(word_stuck, sizeof word_stuck - 1);
    sdk_text_draw_width(grid, sdk_ref_scratch, sdk_point(sdk_left(line) + padding, sdk_top(line) + top),
                        sdk_style_caption | sdk_text_one_line | room << sdk_text_width_shift);
    sdk_a11y_description(grid, sdk_ref_scratch);
    (void)sdk_acts(grid, table_data_grid_action, table_sort_cap);
}

static void paint_rows(SdkNode grid, SdkPoint point, SdkSize size, uint32_t width) {
    uint32_t line = table_row_height();
    uint32_t view = sdk_height(size) > line ? (sdk_height(size) - line) / line : 0;
    uint32_t first = table_first_row(grid);
    uint32_t count = table_row_count(grid);
    uint32_t shown = count > first ? table_less(view, count - first) : 0;
    SdkPoint body = sdk_point(sdk_left(point), sdk_top(point) + line);
    table_a11y_plan(shown);
    for (uint32_t i = 0; i < shown; i++) {
        paint_row(grid, sdk_point(sdk_left(point), sdk_top(body) + line * i), sdk_size(width, sdk_height(size)), first + i);
    }
    if (view > 0) {
        sdk_focus(grid, body, sdk_size(sdk_width(size), line * view));
        sdk_focus(grid, point, sdk_size(sdk_width(size), line * (view + 1)));
    }
    paint_empty(grid, body, sdk_width(size));
    SdkRows rows = {first, view, count};
    sdk_scroll_rows(grid, body, sdk_size(sdk_width(size), line * view), &rows);
    table_report_view(grid, first, shown);
}

static bool figure_pressed(SdkNode grid) {
    bool pressed = false;
    for (uint32_t i = 0; !pressed && i < sdk_child_count(grid); i++) {
        pressed = sdk_mark(sdk_child(grid, i)) != 0;
    }
    return pressed;
}

static void paint_whole(SdkNode grid, SdkPoint point, SdkSize size) {
    if (!figure_pressed(grid)) {
        return;
    }
    uint32_t cursor = table_cursor_row(grid);
    uint32_t place = (cursor - table_first_row(grid) + 1) * table_row_height();
    whole_side = (TableSide){grid, sdk_left(point), sdk_width(size)};
    bool stands = sdk_focused(grid) != 0 && place + table_row_height() <= sdk_height(size);
    walk_row(grid, sdk_point(sdk_left(point), sdk_top(point) + place), size, whole_row | (stands ? table_data_row(grid, cursor) : no_row));
}

static void paint_grid_header(SdkNode node, SdkPoint point, SdkSize size, SdkSize inner) {
    sdk_rect(point, sdk_size(sdk_width(size), table_row_height()), sdk_box_placeholder);
    paint_head_check(node, point);
    walk_row(node, point, inner, header_row);
}

static void paint_empty_focus(SdkNode node, SdkPoint point, SdkSize size) {
    if (table_row_count(node) == 0 && sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
}

void table_grid_paint(SdkNode node, SdkPoint point, SdkSize size) {
    table_build_view(node);
    table_follow_rows(node);
    uint32_t width = table_rows_width(node, size);
    measure_columns(node, width);
    SdkSize inner = sdk_size(width, table_rows_height(node, size));
    table_export_resume(node);
    sdk_rect(point, size, sdk_box_card);
    sdk_clip(node, point, size);
    paint_grid_header(node, point, size, inner);
    paint_rows(node, point, sdk_size(sdk_width(size), sdk_height(inner)), width);
    table_bar_across(node, point, size);
    paint_edges(node, point, inner);
    paint_note(node, point, size);
    paint_whole(node, point, inner);
    paint_empty_focus(node, point, size);
    sdk_a11y(node, sdk_role_grid, sdk_slot_count);
    sdk_a11y_state(node, 0, sdk_slot_count);
}

SdkSize table_column_measure(SdkNode node, SdkSize max) {
    int32_t width = sdk_number(node, table_data_column_width);
    width = table_resized_width(node) > 0 ? (int32_t)table_resized_width(node) : width;
    if (width > 0) {
        return sdk_size((uint32_t)width, table_row_height());
    }
    SdkSize title = sdk_text_size(node, table_data_column_title, sdk_style_strong, 0);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t natural = sdk_width(title) + padding * (table_halves + 1);
    (void)max;
    natural = table_more(natural, table_content_width(node));
    return sdk_size(natural, table_row_height());
}

static uint32_t mark_half(void) {
    return sdk_token(sdk_token_line_height_body) / table_sort_mark_divisor;
}

static void paint_sort(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t half = mark_half();
    uint32_t centre = sdk_left(point) + sdk_width(size) - table_less(sdk_width(size), padding + half);
    SdkPoint middle = sdk_point(centre, sdk_top(point) + sdk_height(size) / table_halves);
    table_triangle(middle, sdk_size(half, half / table_halves), table_sort_mark(node) == table_sort_up, sdk_token(sdk_token_color_primary));
}

static uint32_t title_left(SdkNode node, SdkSize size, uint32_t *style) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t half = mark_half();
    uint32_t mark = table_sort_mark(node) != table_sort_none ? padding + half * table_halves : 0;
    uint32_t room = sdk_width(size) > mark ? sdk_width(size) - mark : 0;
    uint32_t span = room > padding ? room - padding : 0;
    *style = sdk_style_strong | sdk_text_one_line | span << sdk_text_width_shift;
    return table_aligned(table_column_align(node), room, sdk_width(sdk_text_size(node, table_data_column_title, sdk_style_strong, 0)));
}

static void expose_sort(SdkNode node) {
    uint32_t mark = table_sort_mark(node);
    if (mark == table_sort_none) {
        return;
    }
    sdk_scratch_clear();
    if (mark == table_sort_up) {
        table_speak_bytes(word_ascending, sizeof word_ascending - 1);
    } else {
        table_speak_bytes(word_descending, sizeof word_descending - 1);
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

static void paint_header(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t style = 0;
    sdk_rect(point, size, sdk_box_button_borderless | table_states(node) << sdk_variant_shift);
    SdkPoint text = sdk_point(sdk_left(point) + title_left(node, size, &style), sdk_top(point) + table_centered(sdk_height(size), line));
    sdk_text_draw_width(node, table_data_column_title, text, style);
    if (table_sort_mark(node) != table_sort_none) {
        paint_sort(node, point, size);
    }
    table_resize_area(node, point, size);
    sdk_focus(node, point, size);
}

void table_column_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (column_shown(point)) {
        paint_header(node, point, size);
    }
    sdk_a11y(node, sdk_role_columnheader, table_data_column_title);
    expose_sort(node);
}

uint32_t table_column_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    if (table_resizing(node, kind, argument)) {
        return 1;
    }
    if (kind == sdk_event_press) {
        return 1;
    }
    if (!key && (kind != sdk_event_release || argument == 0)) {
        return 0;
    }
    if (table_stuck(sdk_parent(node))) {
        table_set_column_sort(node, table_sort_asked);
        return 1;
    }
    uint32_t next = (table_sort_mark(node) + 1) % table_sort_states;
    table_set_column_sort(node, next);
    table_write_sort(node, next);
    return 1;
}
