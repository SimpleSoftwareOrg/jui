#ifndef JUI_PACKAGES_TABLE_SRC_PARTS_H
#define JUI_PACKAGES_TABLE_SRC_PARTS_H

#include "catalog.h"
#include "packages/table/table.h"

static const uint32_t table_hash_basis = 2166136261u;

enum {
    table_halves = 2,
    table_hidden = 65535,
    table_check_column = 40,
    table_label_width = 120,
    table_triangle_corners = 3,
    table_sort_mark_divisor = 3,
    table_cell_cap = 64,
    table_field_cap = 64,
    table_skip_cap = 63,
    table_content_window = 48,
    table_content_lines = 15,
    table_ms_per_second = 1000,
    table_seconds_per_minute = 60,
    table_minutes_per_hour = 60
};

enum {
    table_check_off = 0,
    table_check_on = 1,
    table_check_mixed = 2
};

__attribute__((warn_unused_result)) uint32_t table_less(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t table_more(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t table_centered(uint32_t outer, uint32_t inner);
__attribute__((warn_unused_result)) uint32_t table_rows_width(SdkNode grid, SdkSize size);
void table_bar_across(SdkNode grid, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t table_skip_at(SdkNode grid, uint32_t place);
__attribute__((warn_unused_result)) uint32_t table_skip_to(SdkNode grid, uint32_t index);
__attribute__((warn_unused_result)) uint32_t table_fill(SdkSize max, uint32_t fallback);
void table_hide_from(SdkNode node, uint32_t first);
__attribute__((warn_unused_result)) uint32_t table_row_height(void);
__attribute__((warn_unused_result)) uint32_t table_body_height(SdkNode grid);
__attribute__((warn_unused_result)) bool table_has_line2(SdkNode grid);
__attribute__((warn_unused_result)) bool table_share_columns(SdkNode grid, uint32_t room);
__attribute__((warn_unused_result)) bool table_shared_width(SdkNode column, uint32_t *width);
__attribute__((warn_unused_result)) bool table_column_hidden(SdkNode grid, uint32_t index);
__attribute__((warn_unused_result)) uint32_t table_more_width(SdkNode grid);
__attribute__((warn_unused_result)) bool table_on_more(SdkNode grid, SdkPoint point);
void table_toggle_expanded(SdkNode grid);
void table_end_expanded(SdkNode grid);
void table_paint_more(SdkNode grid, SdkPoint point, SdkSize size);
void table_measure_columns(SdkNode grid, uint32_t room);
void table_weigh_pins(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_pin_of(SdkNode column);
__attribute__((warn_unused_result)) uint32_t table_column_width(SdkNode column);
__attribute__((warn_unused_result)) uint32_t table_lead_width(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_columns_width(SdkNode grid);
void table_fit_columns(SdkNode grid, uint32_t room);
__attribute__((warn_unused_result)) uint32_t table_side_width(SdkNode grid, uint32_t pin);
__attribute__((warn_unused_result)) uint32_t table_skip_limit(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_column_skip(SdkNode grid);
void table_put_scratch(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint32_t table_middle_width(SdkNode grid, uint32_t index);

typedef struct {
    uint32_t first;
    uint32_t last;
} TableRows;

typedef struct {
    SdkNode grid;
    uint32_t left;
    uint32_t width;
} TableSide;

typedef struct {
    uint64_t identity;
    uint32_t key;
    uint32_t count;
    uint32_t seen;
    uint32_t found;
    uint32_t revision;
    uint32_t texts;
    uint32_t followed_state;
    uint32_t followed_mark;
    bool followed;
    bool ordered;
    bool sized;
    bool stuck;
    bool set;
    uint16_t hidden;
    uint16_t node;
    uint16_t first;
    uint8_t recent;
} TableView;

_Static_assert(table_sort_cap <= UINT8_MAX + 1, "a kept order is uint8_t");

__attribute__((warn_unused_result)) uint32_t table_name_columns(SdkNode grid, uint32_t slot);
__attribute__((warn_unused_result)) SdkNode table_named_column(uint32_t index);
__attribute__((warn_unused_result)) TableBytes table_read(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity);
void table_fold(SdkNode node, uint8_t *text, uint32_t length);
__attribute__((warn_unused_result)) TableBytes table_read_small(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) uint8_t *table_edit_room(void);
__attribute__((warn_unused_result)) TableBytes table_control_bytes(SdkNode grid, uint32_t slot);
__attribute__((warn_unused_result)) TableBytes table_cell_bytes(SdkNode grid, uint32_t field);
__attribute__((warn_unused_result)) uint32_t table_type(SdkNode column);
__attribute__((warn_unused_result)) uint32_t table_column_align(SdkNode column);
__attribute__((warn_unused_result)) bool table_holds_figures(SdkNode column);
__attribute__((warn_unused_result)) bool table_free_column(SdkNode column);
__attribute__((warn_unused_result)) uint32_t table_decimals(SdkNode column);
__attribute__((warn_unused_result)) uint32_t table_figure_text(int64_t number, uint32_t decimals);
__attribute__((warn_unused_result)) bool table_figures_known(SdkNode grid);
__attribute__((warn_unused_result)) bool table_texts_known(SdkNode grid);
void table_size_columns(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_figure_width(SdkNode grid, SdkNode column);
__attribute__((warn_unused_result)) uint32_t table_figure_shape(SdkNode column);
void table_set_figure_shape(SdkNode column, uint32_t shape);
__attribute__((warn_unused_result)) uint32_t table_aligned(uint32_t align, uint32_t width, uint32_t inner);
__attribute__((warn_unused_result)) uint32_t table_row_ref(SdkNode grid, uint32_t row, SdkNode column);
void table_build_view(SdkNode grid);
void table_note_paint(SdkNode grid);
__attribute__((warn_unused_result)) bool table_stuck(SdkNode grid);
__attribute__((warn_unused_result)) bool table_noted(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_rows_height(SdkNode grid, SdkSize size);
void table_set_content(SdkNode column, uint32_t width);
void table_widen(SdkNode column, uint32_t width);
__attribute__((warn_unused_result)) uint32_t table_content_width(SdkNode column);
__attribute__((warn_unused_result)) uint32_t table_cell_width(SdkNode grid, SdkNode column, TableRows rows);
__attribute__((warn_unused_result)) uint32_t table_view_key(SdkNode grid);
void table_rebuild_view(TableView *slot, SdkNode grid, uint32_t key);
__attribute__((warn_unused_result)) uint8_t *table_order(const TableView *slot);
__attribute__((warn_unused_result)) uint32_t table_ordered_row(const TableView *slot, uint32_t index);
void table_view_filter(TableView *slot, SdkNode grid, uint32_t total);
void table_view_sort(TableView *slot, SdkNode grid);
__attribute__((warn_unused_result)) bool table_filtered(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_view_builds(void);
__attribute__((warn_unused_result)) uint32_t table_data_row(SdkNode grid, uint32_t index);
__attribute__((warn_unused_result)) bool table_followed(SdkNode grid);
void table_note_followed(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_sort_mark(SdkNode column);
__attribute__((warn_unused_result)) bool table_shift_held(void);
__attribute__((warn_unused_result)) bool table_row_known(SdkNode grid, uint32_t row);
__attribute__((warn_unused_result)) uint32_t table_row_part(SdkNode grid, uint32_t row);
__attribute__((warn_unused_result)) uint32_t table_cell_name(SdkNode grid, uint32_t row, SdkNode column);
__attribute__((warn_unused_result)) bool table_part_is_key(uint32_t part);
__attribute__((warn_unused_result)) bool table_selected(SdkNode grid, uint32_t row);
void table_select(SdkNode grid, uint32_t row, bool toggles);
void table_select_range(SdkNode grid, uint32_t anchor, uint32_t cursor);
__attribute__((warn_unused_result)) uint32_t table_count_hidden(const TableView *slot, SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_hidden_chosen(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_row_count(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_kept_first(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_first_row(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_cursor_row(SdkNode grid);
void table_follow_rows(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_states(SdkNode node);
void table_triangle(SdkPoint centre, SdkSize half, bool upward, uint32_t colour);
void table_check_box(SdkPoint box, uint32_t check, uint32_t states);
__attribute__((warn_unused_result)) uint32_t table_select_state(SdkNode grid);
void table_select_every(SdkNode grid, bool chosen);
__attribute__((warn_unused_result)) uint32_t table_grid_event(SdkNode node, uint32_t kind, uint32_t argument);
typedef struct {
    uint32_t row;
    uint16_t line;
    uint8_t skip;
    uint8_t has_line2;
} TableRowDraw;

void table_draw_cell(SdkNode grid, const TableRowDraw *draw, SdkNode column, SdkPoint point);
void table_draw_whole(const TableSide *side, uint32_t row, SdkNode column, SdkPoint point);
void table_note_pressed(SdkNode grid, uint32_t place);
void table_speak_bytes(const char *text, uint32_t length);
void table_speak_fit(const uint8_t *bytes, uint32_t length, uint32_t *room);
void table_speak_slot(SdkNode node, uint32_t slot, uint32_t *room);
void table_speak_number(uint64_t value);
__attribute__((warn_unused_result)) bool table_grid_empty(SdkNode grid);
__attribute__((warn_unused_result)) bool table_filter_empty(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_text_room(uint32_t width);
__attribute__((warn_unused_result)) uint32_t table_wrapped_height(SdkNode grid, uint32_t width, uint32_t style, uint32_t line);
__attribute__((warn_unused_result)) uint32_t table_note_height(SdkNode grid, uint32_t width);
__attribute__((warn_unused_result)) uint32_t table_hidden_height(SdkNode grid, uint32_t width, uint32_t hidden);
__attribute__((warn_unused_result)) uint32_t table_empty_height(SdkNode grid, uint32_t width);
void table_draw_note(SdkNode grid, SdkPoint point, SdkSize size);
void table_paint_hidden_note(SdkNode grid, SdkPoint point, SdkSize size, uint32_t hidden);
void table_speak_empty(bool use_filter);
void table_a11y_plan(uint32_t shown, uint32_t line);
void table_a11y_column(void);
void table_row_a11y(SdkNode grid, SdkPoint point, SdkSize size, uint32_t index);
__attribute__((warn_unused_result)) uint32_t table_cell_a11y(SdkNode grid, uint32_t row, SdkNode column, SdkPoint point);
void table_check_a11y(SdkNode grid, uint32_t row, SdkPoint point, uint32_t check);
void table_report_view(SdkNode grid, uint32_t first, uint32_t count);
void table_write_sort(SdkNode column, uint32_t state);
void table_export_resume(SdkNode grid);
__attribute__((warn_unused_result)) uint32_t table_export_csv(SdkNode node, uint32_t grid_text, uint32_t name_text);
__attribute__((warn_unused_result)) uint32_t table_column_sort(SdkNode column);
void table_set_column_sort(SdkNode column, uint32_t sort);
__attribute__((warn_unused_result)) uint32_t table_resized_width(SdkNode column);

__attribute__((warn_unused_result)) uint32_t table_kept_width(SdkNode column);

void table_keep_width(SdkNode column, uint32_t width);
void table_resize_area(SdkNode column, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) bool table_resizing(SdkNode column, uint32_t kind, uint32_t argument);

void table_grid_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize table_grid_measure(SdkNode node, SdkSize max);
void table_grid_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize table_column_measure(SdkNode node, SdkSize max);
void table_column_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t table_column_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize table_pager_measure(SdkNode node, SdkSize max);
void table_pager_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t table_pager_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize table_details_measure(SdkNode node, SdkSize max);
void table_details_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize table_item_measure(SdkNode node, SdkSize max);
void table_item_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize table_figure_measure(SdkNode node, SdkSize max);
void table_figure_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif
