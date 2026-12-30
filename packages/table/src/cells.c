#include "packages/form/money.h"
#include "parts.h"

enum {
    usual_decimals = 2,
    code_bytes = 3,
    decimals_kept = 4,
    component_shift = 32,
    icon_check = 8,
    dash_lead = 0xE2
};

static const char no_room[] = "###";
static const uint32_t no_figure = UINT32_MAX;
static const char line_sep[] = ", ";
static const char word_yes[] = "yes";
static const char word_no[] = "no";
static const int64_t figure_most = 9007199254740991;

typedef struct {
    uint64_t identity;
    uint32_t revision;
    uint32_t decimals;
} KeptDecimals;

static KeptDecimals kept[decimals_kept];
static uint8_t field_text[table_field_cap];

static bool figures(uint32_t type) {
    return type == table_data_column_type_number || type == table_data_column_type_money;
}

bool table_holds_figures(SdkNode column) {
    return figures(table_type(column));
}

static uint32_t align_of(SdkNode column, uint32_t type) {
    int32_t align = sdk_number(column, table_data_column_align);
    if (align > 0) {
        return (uint32_t)align;
    }
    return figures(type) ? table_data_column_align_end : table_data_column_align_start;
}

uint32_t table_column_align(SdkNode column) {
    return align_of(column, table_type(column));
}

void table_put_scratch(const uint8_t *bytes, uint32_t length) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < length && sdk_scratch_put(bytes[i]) != 0; i++) {
    }
}

static uint32_t read_decimals(SdkNode column) {
    if (table_type(column) != table_data_column_type_money) {
        return 0;
    }
    TableBytes code = table_read(column, table_data_column_currency, field_text, table_field_cap);
    return code.length == code_bytes ? form_currency_digits(code.bytes) : usual_decimals;
}

uint32_t table_decimals(SdkNode column) {
    uint64_t identity = sdk_identity(column);
    uint32_t revision = sdk_content_revision();
    KeptDecimals *slot = &kept[(identity >> component_shift) % decimals_kept];
    if (slot->identity != identity || slot->revision != revision) {
        *slot = (KeptDecimals){identity, revision, read_decimals(column)};
    }
    return slot->decimals;
}

uint32_t table_figure_text(int64_t number, uint32_t decimals) {
    uint8_t digits[table_fixed_bytes];
    uint32_t length = table_format_fixed(number, decimals, digits, table_fixed_bytes);
    table_put_scratch(digits, length);
    return sdk_ref_scratch;
}

static bool unsure(int64_t number) {
    return number == 0 || number >= figure_most || number <= -figure_most;
}

static uint32_t figure_text(SdkNode grid, uint32_t field, uint32_t decimals) {
    int64_t number = sdk_number_wide(grid, field);
    uint32_t figure = unsure(number) ? sdk_figure(grid, field, 0, 0) : 0;
    if (figure != 0 && sdk_text_byte(grid, figure, 0) == dash_lead) {
        return figure;
    }
    return table_figure_text(number, decimals);
}

static uint32_t cell_room(uint32_t width) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    return width > padding * table_halves ? width - padding * table_halves : 0;
}

static uint32_t cell_span(uint32_t width) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    return width > padding ? width - padding : 0;
}

uint32_t table_aligned(uint32_t align, uint32_t width, uint32_t inner) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t room = cell_room(width);
    if (align == table_data_column_align_end) {
        return padding + (room > inner ? room - inner : 0);
    }
    return align == table_data_column_align_center ? padding + table_centered(room, inner) : padding;
}

typedef struct {
    SdkPoint point;
    uint32_t text;
    uint32_t field;
    uint16_t width;
    uint16_t inner;
    uint16_t line;
    uint8_t align;
    uint8_t type;
    uint8_t has_line2;
} Cell;

static void draw_answer(uint32_t entry, SdkNode column, const Cell *cell, bool yes) {
    sdk_scratch_clear();
    table_speak_bytes(yes ? word_yes : word_no, yes ? sizeof word_yes - 1 : sizeof word_no - 1);
    sdk_a11y_row_text(entry, sdk_ref_scratch);
    if (yes) {
        uint32_t tick = sdk_token(sdk_token_icon_size);
        uint32_t left = table_aligned(align_of(column, table_data_column_type_boolean), sdk_width(sdk_child_size(column)), tick);
        sdk_icon(cell->point + sdk_point(left, table_centered(cell->line, tick)), sdk_size(tick, tick), icon_check, sdk_style_body);
    }
}

static uint32_t text_width(SdkNode grid, uint32_t text) {
    return sdk_width(sdk_text_size(grid, text, sdk_style_body, 0));
}

static uint32_t short_text(SdkNode grid, uint32_t field, uint32_t decimals, uint32_t room) {
    uint32_t text = sdk_figure(grid, field, 0, sdk_format_compact | decimals);
    uint32_t last = sdk_text_byte(grid, text, sdk_text_length(grid, text) - 1);
    if (last > '9' && text_width(grid, text) <= room) {
        return text;
    }
    sdk_scratch_clear();
    table_speak_bytes(no_room, sizeof no_room - 1);
    return sdk_ref_scratch;
}

static uint32_t told_text(SdkNode grid, uint32_t field, uint32_t decimals, uint32_t entry) {
    uint32_t text = decimals == no_figure ? field : figure_text(grid, field, decimals);
    sdk_a11y_row_text(entry, text);
    return text;
}

static void draw_text(SdkNode grid, const Cell *cell) {
    uint32_t left = sdk_left(cell->point) + table_aligned(cell->align, cell->width, cell->inner);
    uint32_t top = sdk_top(cell->point) + table_centered(cell->line, sdk_token(sdk_token_line_height_body));
    uint32_t style = sdk_style_body | sdk_text_one_line | cell_span(cell->width) << sdk_text_width_shift;
    sdk_text_draw_width(grid, cell->text, sdk_point(left, top), style);
}

static uint32_t line2_ref(SdkNode grid, uint32_t row, SdkNode column) {
    if (sdk_text_length(column, table_data_column_line2) == 0) {
        return 0;
    }
    sdk_row_key(column, table_data_column_line2);
    uint32_t ref = sdk_row_field(grid, table_data_grid_rows, row);
    return sdk_text_length(grid, ref) > 0 ? ref : 0;
}

static void draw_two_lines(SdkNode grid, const Cell *cell, uint32_t second, uint32_t entry) {
    uint32_t line1 = sdk_token(sdk_token_line_height_body);
    uint32_t line2 = sdk_token(sdk_token_line_height_caption);
    uint32_t top = sdk_top(cell->point) + table_centered(cell->line, line1 + line2);
    uint32_t span = cell_span(cell->width);
    uint32_t left1 = sdk_left(cell->point) + table_aligned(cell->align, cell->width, cell->inner);
    uint32_t inner2 = sdk_width(sdk_text_size(grid, second, sdk_style_caption, 0));
    uint32_t left2 = sdk_left(cell->point) + table_aligned(cell->align, cell->width, inner2);
    sdk_text_draw_width(grid, cell->text, sdk_point(left1, top), sdk_style_body | sdk_text_one_line | span << sdk_text_width_shift);
    sdk_text_draw_width(grid, second, sdk_point(left2, top + line1), sdk_style_caption | sdk_text_one_line | span << sdk_text_width_shift);
    if (entry != sdk_node_none) {
        uint32_t room = table_text_cap;
        sdk_scratch_clear();
        table_speak_slot(grid, cell->text, &room);
        table_speak_fit((const uint8_t *)line_sep, sizeof line_sep - 1, &room);
        table_speak_slot(grid, second, &room);
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    }
}

static void draw_cell_content(SdkNode grid, uint32_t row, SdkNode column, Cell *cell) {
    uint32_t decimals = figures(cell->type) ? table_decimals(column) : no_figure;
    uint32_t entry = table_cell_a11y(grid, row, column, cell->point);
    cell->text = told_text(grid, cell->field, decimals, entry);
    cell->inner = table_less(text_width(grid, cell->text), UINT16_MAX) & UINT16_MAX;
    if (decimals != no_figure && cell->inner > cell_span(cell->width)) {
        cell->text = short_text(grid, cell->field, decimals, cell_span(cell->width));
        cell->inner = table_less(text_width(grid, cell->text), UINT16_MAX) & UINT16_MAX;
    }
    uint32_t second = decimals == no_figure && cell->has_line2 != 0 ? line2_ref(grid, row, column) : 0;
    if (second != 0) {
        draw_two_lines(grid, cell, second, entry);
    } else {
        draw_text(grid, cell);
    }
}

void table_draw_cell(SdkNode grid, const TableRowDraw *draw, SdkNode column, SdkPoint point) {
    uint32_t field = table_row_ref(grid, draw->row, column);
    if (sdk_text_length(grid, field) == 0) {
        (void)table_cell_a11y(grid, draw->row, column, point);
        return;
    }
    uint32_t type = table_type(column);
    uint16_t col_width = table_less(sdk_width(sdk_child_size(column)), UINT16_MAX) & UINT16_MAX;
    uint8_t col_align = align_of(column, type) & UINT8_MAX;
    Cell cell = {point, 0, field, col_width, 0, draw->line, col_align, type & UINT8_MAX, draw->has_line2};
    if (type == table_data_column_type_boolean) {
        draw_answer(table_cell_a11y(grid, draw->row, column, point), column, &cell, sdk_number(grid, field) != 0);
        return;
    }
    draw_cell_content(grid, draw->row, column, &cell);
}

void table_draw_whole(const TableSide *side, uint32_t row, SdkNode column, SdkPoint point) {
    SdkNode grid = side->grid;
    uint32_t field = table_row_ref(grid, row, column);
    uint32_t width = sdk_width(sdk_child_size(column));
    if (sdk_text_length(grid, field) == 0) {
        return;
    }
    uint32_t text = figure_text(grid, field, table_decimals(column));
    SdkSize inner = sdk_text_size(grid, text, sdk_style_body, 0);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t room = sdk_width(inner) + padding * table_halves;
    if (sdk_width(inner) <= cell_span(width) || room > side->width) {
        return;
    }
    uint32_t left = table_more(sdk_left(point) + width, side->left + room) - room;
    uint32_t height = table_body_height(grid);
    sdk_rect(sdk_point(left, sdk_top(point)), sdk_size(room, height), sdk_box_card);
    SdkPoint place = sdk_point(left + padding, sdk_top(point) + table_centered(height, sdk_height(inner)));
    sdk_text_draw_width(grid, text, place, sdk_style_body | sdk_text_one_line | sdk_width(inner) << sdk_text_width_shift);
}

uint32_t table_cell_width(SdkNode grid, SdkNode column, TableRows rows) {
    uint32_t type = table_type(column);
    uint32_t widest = 0;
    for (uint32_t row = rows.first; type != table_data_column_type_boolean && row < rows.last; row++) {
        uint32_t field = table_row_ref(grid, row, column);
        if (sdk_text_length(grid, field) > 0) {
            widest = table_more(widest, sdk_width(sdk_text_size(grid, field, sdk_style_body, 0)));
        }
    }
    uint32_t cap = sdk_token(sdk_token_line_height_body) * table_content_lines;
    return table_less(widest + sdk_token(sdk_token_control_padding) * (table_halves + 1), cap);
}

uint32_t table_sort_mark(SdkNode column) {
    SdkNode grid = sdk_parent(column);
    if (grid != sdk_node_none && table_stuck(grid)) {
        return table_sort_none;
    }
    if (grid == sdk_node_none || sdk_text_length(grid, table_data_grid_sort) == 0) {
        return table_column_sort(column) % table_sort_states;
    }
    TableBytes sort = table_control_bytes(grid, table_data_grid_sort);
    return table_sort_state(sort, table_read(column, table_data_column_field, field_text, table_field_cap));
}

static void drop_own_sort(SdkNode grid, SdkNode column) {
    if (sdk_text_length(grid, table_data_grid_sort) > 0 || sdk_acts(grid, table_data_grid_action, 0) == 0) {
        table_set_column_sort(column, table_sort_none);
    }
}

static bool edit_sort(SdkNode grid, TableSortEdit edit, TableText *out) {
    bool whole = !edit.adds || sdk_text_copy(grid, table_data_grid_sort, 0) <= table_text_cap;
    return whole && table_sort_edit(table_control_bytes(grid, table_data_grid_sort), edit, out);
}

static void clear_others(SdkNode grid, SdkNode column) {
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode other = sdk_child(grid, i);
        if (other != column && table_column_sort(other) != table_sort_none) {
            table_set_column_sort(other, table_sort_none);
        }
    }
}

void table_write_sort(SdkNode column, uint32_t state) {
    SdkNode grid = sdk_parent(column);
    TableSortEdit edit = {table_read(column, table_data_column_field, field_text, table_field_cap), state, false};
    edit.adds = table_shift_held();
    TableText out = {table_edit_room(), 0, table_text_cap};
    if (grid == sdk_node_none) {
        return;
    }
    if (!edit_sort(grid, edit, &out)) {
        drop_own_sort(grid, column);
        return;
    }
    if (!edit.adds) {
        clear_others(grid, column);
    }
    table_put_scratch(out.bytes, out.length);
    sdk_write_to(column, grid, table_data_grid_sort, sdk_ref_scratch);
    drop_own_sort(grid, column);
    (void)sdk_action(grid, table_data_grid_action);
}
