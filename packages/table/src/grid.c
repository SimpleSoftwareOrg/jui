#include "parts.h"

enum {
    body_window = 48,
    edge_width = 600,
    mark_edge = 1,
    mark_focus = 2
};

typedef struct {
    uint32_t row;
    uint32_t room;
    uint16_t line;
    uint8_t skip;
    uint8_t has_line2;
} RowPick;

static const uint32_t header_row = UINT32_MAX;
static const uint32_t press_row = 0x80000000u;
static const uint32_t whole_row = 0x40000000u;
static const uint32_t no_row = 0x3FFFFFFFu;
static const char word_ascending[] = "ascending";
static const char word_descending[] = "descending";
static const char word_stuck[] = "More than 256 rows: not sorted or filtered";
_Static_assert(table_sort_cap == 256, "word_stuck names table_sort_cap");

static uint32_t note_height(SdkNode grid, uint32_t width) {
    return table_noted(grid) ? table_row_height() : table_hidden_height(grid, width, table_hidden_chosen(grid));
}

uint32_t table_rows_height(SdkNode grid, SdkSize size) {
    uint32_t below = note_height(grid, sdk_width(size)) + (table_skip_limit(grid) > 0 ? sdk_scroll_room() : 0);
    return sdk_height(size) > below ? sdk_height(size) - below : 0;
}

static uint32_t shown_rows(SdkNode grid, SdkSize max) {
    uint32_t rows = table_less(table_row_count(grid), body_window);
    uint32_t height = sdk_height(max), head = table_row_height();
    if (height < sdk_pack_mask && height > head) {
        rows = table_less(rows, (height - head) / table_body_height(grid));
    }
    return table_more(rows, 1);
}

static bool rows_beyond(SdkNode grid, uint32_t height) {
    uint32_t head = table_row_height();
    return height <= head ? table_row_count(grid) > 0 : table_row_count(grid) > (height - head) / table_body_height(grid);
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

void table_grid_constrain(SdkNode node, SdkSize max) {
    if (sdk_width(max) < edge_width) {
        sdk_edge(node);
    }
    sdk_scroller(node, sdk_axis_vertical);
    sdk_scroller(node, sdk_axis_horizontal);
}

SdkSize table_grid_measure(SdkNode node, SdkSize max) {
    table_build_view(node);
    uint32_t extra = table_hidden_height(node, sdk_width(max), table_hidden_chosen(node));
    uint32_t body = table_more(table_body_height(node) * shown_rows(node, max), table_empty_height(node, sdk_width(max)));
    SdkSize rows = sdk_size(sdk_width(max), table_row_height() + body);
    (void)table_share_columns(node, sdk_width(max));
    uint32_t width = table_rows_width(node, rows);
    table_measure_columns(node, width);
    uint32_t height = sdk_height(rows) + extra + (table_columns_width(node) > width ? sdk_scroll_room() : 0);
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
        TableRowDraw draw = {row, pick->line, pick->skip, pick->has_line2};
        table_draw_cell(grid, &draw, column, point);
    }
}

static uint32_t walk_side(SdkNode grid, uint32_t pin, SdkPoint point, const RowPick *pick) {
    uint32_t start = sdk_left(point), left = start, seen = 0, count = sdk_child_count(grid);
    bool open = true;
    for (uint32_t i = 0; i < count; i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_column_hidden(grid, i)) {
            show_column(grid, column, sdk_point(table_hidden, table_hidden), pick);
            continue;
        }
        if (table_pin_of(column) != pin) { continue; }
        uint32_t width = table_column_width(column);
        bool fits = open && seen >= pick->skip && (left - start + width <= pick->room || left == start);
        open = fits || seen < pick->skip;
        seen++;
        show_column(grid, column, fits ? sdk_point(left, sdk_top(point)) : sdk_point(table_hidden, table_hidden), pick);
        left += fits ? width : 0;
    }
    return left;
}

static uint32_t tail_left(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t usable = sdk_width(size) > table_more_width(grid) ? sdk_width(size) - table_more_width(grid) : 0;
    uint32_t right = sdk_left(point) + usable;
    uint32_t tail = table_side_width(grid, table_data_column_pinned_end);
    return right > tail ? right - tail : sdk_left(point);
}

static void walk_row(SdkNode grid, SdkPoint point, SdkSize size, const TableRowDraw *draw) {
    uint32_t top = sdk_top(point), tail = tail_left(grid, point, size);
    RowPick pick = {draw->row, UINT32_MAX, draw->line, 0, draw->has_line2};
    uint32_t middle = walk_side(grid, table_data_column_pinned_start, sdk_point(sdk_left(point) + table_lead_width(grid), top), &pick);
    pick.room = tail > middle ? tail - middle : 0;
    pick.skip = draw->skip;
    uint32_t end = walk_side(grid, table_data_column_pinned_none, sdk_point(middle, top), &pick);
    pick.room = UINT32_MAX;
    pick.skip = 0;
    (void)walk_side(grid, table_data_column_pinned_end, sdk_point(table_more(end, tail), top), &pick);
}

void table_note_pressed(SdkNode grid, uint32_t place) {
    TableRowDraw draw = {press_row | place, 0, table_column_skip(grid) & UINT8_MAX, 0};
    walk_row(grid, 0, sdk_size(table_rows_width(grid, sdk_child_size(grid)), 0), &draw);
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

static void paint_check(SdkNode grid, SdkPoint point, uint32_t line, uint32_t check_states_pair) {
    if (table_lead_width(grid) == 0) {
        return;
    }
    uint32_t size = sdk_token(sdk_token_check_size);
    SdkPoint box = sdk_point(sdk_left(point) + table_centered(table_check_column, size), sdk_top(point) + table_centered(line, size));
    table_check_box(box, check_states_pair & (table_check_on | table_check_mixed), check_states_pair >> table_halves);
}

static uint32_t check_states(SdkNode grid, bool pointed) {
    if (!pointed || table_lead_width(grid) == 0 || sdk_left(sdk_hover_point(grid)) >= table_check_column) {
        return 0;
    }
    sdk_hover_takes(grid, 1);
    return sdk_variant_hover;
}

static bool row_pointed(SdkNode grid, uint32_t shown_row, uint32_t head, uint32_t line) {
    SdkPoint where = sdk_hover_point(grid);
    uint32_t top = sdk_top(where);
    if (where == sdk_hover_none) {
        return false;
    }
    return shown_row == 0 ? top < head : (top >= head && (top - head) / line + 1 == shown_row);
}

static void paint_edge_lines(SdkPoint point, SdkSize line, uint32_t box) {
    uint32_t thin = sdk_token(sdk_token_border_width);
    SdkSize across = sdk_size(sdk_width(line), thin);
    sdk_rect(point, across, box);
    sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + sdk_height(line) - thin), across, box);
}

static void paint_row_fill(SdkPoint point, SdkSize line, bool selected, bool pointed) {
    if (selected) {
        sdk_rect(point, line, sdk_box_selection);
    }
    if (!selected && pointed) {
        sdk_rect(point, line, sdk_box_button_borderless | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    }
}

static void paint_head_check(SdkNode grid, SdkPoint point) {
    if (table_lead_width(grid) == 0) {
        return;
    }
    uint32_t head = table_row_height(), check = table_select_state(grid);
    paint_check(grid, point, head, check | check_states(grid, row_pointed(grid, 0, head, head)) << table_halves);
    table_check_a11y(grid, header_row, point, check);
}

static void paint_row_marks(SdkNode grid, SdkPoint point, SdkSize box, uint32_t row_state) {
    if ((row_state & mark_edge) != 0) {
        paint_edge_lines(point, box, sdk_box_button_primary | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    }
    if ((row_state & mark_focus) != 0 && sdk_focus_visible(grid) != 0) {
        sdk_rect(point, box, sdk_box_focus_ring);
    }
}

static void paint_row(SdkNode grid, SdkPoint point, SdkSize size, const TableRowDraw *look) {
    uint32_t head = table_row_height(), line = look->line, thin = sdk_token(sdk_token_divider_thickness);
    uint32_t row = table_data_row(grid, look->row);
    bool selected = table_selected(grid, row), pointed = row_pointed(grid, look->row - table_first_row(grid) + 1, head, line);
    SdkSize box = sdk_size(sdk_width(size), line);
    paint_row_fill(point, box, selected, pointed);
    paint_check(grid, point, line, (selected ? table_check_on : table_check_off) | check_states(grid, pointed) << table_halves);
    table_row_a11y(grid, point, size, look->row);
    TableRowDraw draw = {row, look->line, look->skip, look->has_line2};
    walk_row(grid, point, size, &draw);
    sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + line - thin), sdk_size(sdk_width(size), thin), sdk_box_divider);
    paint_row_marks(grid, point, box, (selected && pointed ? mark_edge : 0) | (look->row == table_cursor_row(grid) ? mark_focus : 0));
}

static void draw_empty_text(SdkNode grid, SdkPoint body, uint32_t slot, uint32_t width) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t room = table_text_room(width);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    if (slot == sdk_ref_scratch && table_filter_empty(grid)) {
        uint32_t text_h = sdk_height(sdk_text_size(grid, slot, sdk_style_body, room));
        uint32_t top = sdk_top(body) + table_centered(table_wrapped_height(grid, width, sdk_style_body, line), text_h);
        sdk_text_draw_width(grid, slot, sdk_point(sdk_left(body) + padding, top), sdk_style_body | room << sdk_text_width_shift);
        return;
    }
    uint32_t top = sdk_top(body) + table_centered(table_row_height(), line);
    sdk_text_draw(grid, slot, sdk_point(sdk_left(body) + padding, top), sdk_style_body | sdk_text_one_line | room << sdk_text_width_shift);
}

static void paint_empty(SdkNode grid, SdkPoint body, uint32_t width) {
    if (!table_grid_empty(grid)) {
        return;
    }
    uint32_t slot = table_data_grid_empty_text;
    bool use_filter = table_filter_empty(grid);
    if (use_filter || sdk_text_length(grid, slot) == 0) {
        table_speak_empty(use_filter);
        slot = sdk_ref_scratch;
    }
    draw_empty_text(grid, body, slot, width);
    if (table_hidden_chosen(grid) == 0) {
        sdk_a11y_description(grid, slot);
    }
}

static void paint_other_note(SdkNode grid, SdkPoint point, SdkSize size) {
    uint32_t hidden = table_hidden_chosen(grid);
    if (hidden > 0) {
        table_paint_hidden_note(grid, point, size, hidden);
    } else if (!table_grid_empty(grid) && sdk_text_length(grid, table_data_grid_resize_hint) > 0) {
        sdk_a11y_description(grid, table_data_grid_resize_hint);
    }
}

static void paint_note(SdkNode grid, SdkPoint point, SdkSize size) {
    if (!table_noted(grid)) {
        paint_other_note(grid, point, size);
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

static void finish_rows(SdkNode grid, SdkPoint point, SdkSize size, const TableRowDraw *look) {
    uint32_t view = look->row, head = table_row_height(), line = look->line;
    SdkPoint body = sdk_point(sdk_left(point), sdk_top(point) + head);
    if (view > 0) {
        sdk_focus(grid, body, sdk_size(sdk_width(size), line * view));
        sdk_focus(grid, point, sdk_size(sdk_width(size), head + line * view));
    }
    paint_empty(grid, body, sdk_width(size));
    SdkRows rows = {table_first_row(grid), view, table_row_count(grid)};
    sdk_scroll_rows(grid, body, sdk_size(sdk_width(size), line * view), &rows);
}

static void paint_rows(SdkNode grid, SdkPoint point, SdkSize size, uint32_t width) {
    uint32_t head = table_row_height();
    bool has_line2 = table_has_line2(grid);
    uint32_t line = has_line2 ? table_more(head, sdk_token(sdk_token_line_height_body) + sdk_token(sdk_token_line_height_caption)) : head;
    uint32_t view = sdk_height(size) > head ? (sdk_height(size) - head) / line : 0;
    uint32_t first = table_first_row(grid), count = table_row_count(grid);
    uint32_t shown = count > first ? table_less(view, count - first) : 0;
    SdkPoint body = sdk_point(sdk_left(point), sdk_top(point) + head);
    table_a11y_plan(shown, line);
    TableRowDraw look = {0, table_less(line, UINT16_MAX) & UINT16_MAX, table_column_skip(grid) & UINT8_MAX, has_line2 ? 1 : 0};
    for (uint32_t i = 0; i < shown; i++) {
        look.row = first + i;
        paint_row(grid, sdk_point(sdk_left(point), sdk_top(body) + line * i), sdk_size(width, sdk_height(size)), &look);
    }
    look.row = view;
    finish_rows(grid, point, size, &look);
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
    uint32_t body = table_body_height(grid);
    uint32_t place = table_row_height() + (cursor - table_first_row(grid)) * body;
    whole_side = (TableSide){grid, sdk_left(point), sdk_width(size)};
    bool stands = sdk_focused(grid) != 0 && place + body <= sdk_height(size);
    uint32_t row = whole_row | (stands ? table_data_row(grid, cursor) : no_row);
    TableRowDraw draw = {row, table_less(body, UINT16_MAX) & UINT16_MAX, table_column_skip(grid) & UINT8_MAX, 0};
    walk_row(grid, sdk_point(sdk_left(point), sdk_top(point) + place), size, &draw);
}

static void paint_grid_header(SdkNode node, SdkPoint point, SdkSize size, SdkSize inner) {
    sdk_rect(point, sdk_size(sdk_width(size), table_row_height()), sdk_box_placeholder);
    paint_head_check(node, point);
    TableRowDraw head = {header_row, 0, table_column_skip(node) & UINT8_MAX, 0};
    walk_row(node, point, inner, &head);
    table_paint_more(node, point, inner);
}

static void paint_empty_focus(SdkNode node, SdkPoint point, SdkSize size) {
    if (table_row_count(node) == 0 && sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
}

static uint32_t layout_grid(SdkNode node, SdkSize size) {
    table_build_view(node);
    table_follow_rows(node);
    (void)table_share_columns(node, sdk_width(size));
    uint32_t width = table_rows_width(node, size);
    table_measure_columns(node, width);
    return width;
}

void table_grid_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t width = layout_grid(node, size);
    table_end_expanded(node);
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
    uint32_t shared = 0;
    if (table_shared_width(node, &shared)) {
        return sdk_size(shared, table_row_height());
    }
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
    uint32_t padding = sdk_token(sdk_token_control_padding), half = mark_half();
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
