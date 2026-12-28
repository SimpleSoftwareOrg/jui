#include "parts.h"

enum {
    default_columns = 3,
    details_width = 480,
    details_columns_cap = 12
};

static uint32_t column_count(SdkNode node) {
    int32_t columns = sdk_number(node, table_descriptions_columns);
    return columns > 0 ? (uint32_t)columns : default_columns;
}

static uint32_t span_of(SdkNode item, uint32_t columns) {
    int32_t span = sdk_number(item, table_description_item_span);
    return table_less(span > 0 ? (uint32_t)span : 1, columns);
}

static bool stacked(SdkNode node) {
    return sdk_number(node, table_descriptions_layout) == table_descriptions_layout_vertical;
}

static uint32_t title_style(SdkNode node) {
    return sdk_child_count(node) == 0 ? sdk_style_heading : sdk_style_strong;
}

static uint32_t heading(SdkNode node, uint32_t width) {
    if (sdk_text_length(node, table_descriptions_title) == 0) {
        return 0;
    }
    uint32_t space = sdk_child_count(node) > 0 ? sdk_token(sdk_token_gap) * table_halves : sdk_heading_space(node);
    return sdk_height(sdk_text_size(node, table_descriptions_title, title_style(node), width)) + space;
}

typedef struct {
    uint32_t columns;
    uint32_t width;
    uint32_t labels[details_columns_cap];
} Layout;

typedef struct {
    SdkNode item;
    uint32_t column;
    uint32_t left;
    uint32_t width;
    uint32_t room;
    uint32_t end;
} Cell;

static Cell cell_after(SdkNode node, const Layout *layout, uint32_t index, uint32_t used) {
    SdkNode item = sdk_child(node, index);
    uint32_t span = span_of(item, layout->columns);
    uint32_t start = used + span > layout->columns ? 0 : used;
    bool more = index + 1 < sdk_child_count(node) && start + span + span_of(sdk_child(node, index + 1), layout->columns) <= layout->columns;
    uint32_t unit = layout->width / layout->columns;
    uint32_t width = more ? unit * span : layout->width - unit * start;
    uint32_t gap = more ? table_less(sdk_token(sdk_token_gap), width) : 0;
    Cell cell = {item, start, unit * start, width, width - gap, start + span};
    return cell;
}

static SdkSize value_size(SdkNode item) {
    return sdk_child_count(item) > 0 ? sdk_child_size(sdk_child(item, 0)) : 0;
}

static uint32_t label_width(SdkNode item) {
    uint32_t label = sdk_width(sdk_text_size(item, table_description_item_label, sdk_style_caption, 0));
    return label > 0 ? label + sdk_token(sdk_token_gap) : 0;
}

static uint32_t value_room(const Cell *cell) {
    uint32_t value = sdk_width(value_size(cell->item));
    return cell->room > value ? cell->room - value : 0;
}

static bool beside(const Layout *layout, const Cell *cell) {
    uint32_t label = table_more(layout->labels[cell->column], label_width(cell->item));
    return label + sdk_width(value_size(cell->item)) <= cell->room;
}

static void share_labels(SdkNode node, Layout *layout) {
    uint32_t used = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        Cell cell = cell_after(node, layout, i, used);
        uint32_t label = label_width(cell.item);
        layout->labels[cell.column] = table_more(layout->labels[cell.column], label <= value_room(&cell) ? label : 0);
        used = cell.end;
    }
}

static void widen_labels(SdkNode node, Layout *layout) {
    uint32_t spare[details_columns_cap] = {0};
    uint32_t used = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        Cell cell = cell_after(node, layout, i, used);
        uint32_t room = beside(layout, &cell) ? table_less(value_room(&cell), cell.width / table_halves) : table_label_width;
        spare[cell.column] = table_more(spare[cell.column], room < table_label_width ? table_label_width - room : 0);
        used = cell.end;
    }
    for (uint32_t column = 0; column < layout->columns; column++) {
        layout->labels[column] = table_more(layout->labels[column], table_label_width - spare[column]);
    }
}

static bool cell_fits(SdkNode node, const Layout *layout, const Cell *cell) {
    uint32_t widest = table_more(label_width(cell->item), sdk_width(value_size(cell->item)));
    return stacked(node) ? widest <= cell->room : beside(layout, cell);
}

static bool columns_fit(SdkNode node, const Layout *layout) {
    uint32_t used = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        Cell cell = cell_after(node, layout, i, used);
        if (!cell_fits(node, layout, &cell)) {
            return false;
        }
        used = cell.end;
    }
    return true;
}

static Layout layout_with(SdkNode node, uint32_t width, uint32_t columns) {
    Layout layout = {.columns = columns, .width = width};
    share_labels(node, &layout);
    return layout;
}

static Layout layout_of(SdkNode node, uint32_t width) {
    Layout layout = layout_with(node, width, table_less(column_count(node), details_columns_cap));
    while (layout.columns > 1 && !columns_fit(node, &layout)) {
        layout = layout_with(node, width, layout.columns - 1);
    }
    widen_labels(node, &layout);
    return layout;
}

static uint32_t label_above(SdkNode node, const Layout *layout, const Cell *cell) {
    if (!stacked(node) && beside(layout, cell)) {
        return 0;
    }
    SdkSize label = sdk_text_size(cell->item, table_description_item_label, sdk_style_caption, cell->room);
    return table_more(sdk_height(label), sdk_token(sdk_token_line_height_caption));
}

static uint32_t cell_height(SdkNode node, const Layout *layout, const Cell *cell) {
    uint32_t value = table_more(sdk_height(value_size(cell->item)), sdk_token(sdk_token_line_height_body));
    return label_above(node, layout, cell) + value + sdk_token(sdk_token_gap) * table_halves;
}

static uint32_t row_height(SdkNode node, const Layout *layout, uint32_t first) {
    Cell cell = cell_after(node, layout, first, 0);
    uint32_t height = cell_height(node, layout, &cell);
    for (uint32_t i = first + 1; i < sdk_child_count(node); i++) {
        cell = cell_after(node, layout, i, cell.end);
        if (cell.left == 0) {
            return height;
        }
        height = table_more(height, cell_height(node, layout, &cell));
    }
    return height;
}

SdkSize table_details_measure(SdkNode node, SdkSize max) {
    uint32_t width = table_fill(max, details_width);
    Layout layout = layout_of(node, width);
    uint32_t height = heading(node, width);
    uint32_t used = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        Cell cell = cell_after(node, &layout, i, used);
        height += cell.left == 0 ? row_height(node, &layout, i) : 0;
        used = cell.end;
    }
    return sdk_size(width, height);
}

static uint32_t label_drop(uint32_t above) {
    uint32_t body = sdk_token(sdk_token_line_height_body);
    uint32_t caption = sdk_token(sdk_token_line_height_caption);
    return above == 0 && body > caption ? (body - caption) / table_halves : 0;
}

static void paint_item(SdkNode node, const Layout *layout, const Cell *cell, SdkPoint corner) {
    uint32_t top = sdk_top(corner) + sdk_token(sdk_token_gap);
    uint32_t above = label_above(node, layout, cell);
    uint32_t label = above > 0 ? 0 : layout->labels[cell->column];
    uint32_t width = above > 0 ? cell->room : label_width(cell->item);
    SdkPoint start = sdk_point(sdk_left(corner), top + label_drop(above));
    sdk_text_draw_width(cell->item, table_description_item_label, start, sdk_style_caption | width << sdk_text_width_shift);
    if (sdk_child_count(cell->item) > 0) {
        SdkPoint value = sdk_point(sdk_left(corner) + label, top + above);
        sdk_place(sdk_child(cell->item, 0), value, sdk_size(cell->room > label ? cell->room - label : 0, sdk_height(value_size(cell->item))));
    }
}

static void paint_border(SdkNode node, const Cell *cell, SdkPoint corner, uint32_t height) {
    if (sdk_number(node, table_descriptions_bordered) != 0) {
        uint32_t thin = sdk_token(sdk_token_divider_thickness);
        sdk_rect(sdk_point(sdk_left(corner), sdk_top(corner) + height - thin), sdk_size(cell->width, thin), sdk_box_divider);
    }
}

static void paint_title(SdkNode node, SdkPoint point, uint32_t width) {
    bool alone = sdk_child_count(node) == 0 && sdk_text_length(node, table_descriptions_title) > 0;
    SdkPoint title = sdk_point(sdk_left(point), sdk_top(point) + (alone ? sdk_heading_space(node) : 0));
    sdk_text_draw_width(node, table_descriptions_title, title, title_style(node) | width << sdk_text_width_shift);
    sdk_a11y(node, alone ? sdk_role_heading : sdk_role_list, table_descriptions_title);
}

void table_details_paint(SdkNode node, SdkPoint point, SdkSize size) {
    Layout layout = layout_of(node, sdk_width(size));
    uint32_t top = sdk_top(point) + heading(node, sdk_width(size));
    uint32_t used = 0;
    uint32_t row = 0;
    paint_title(node, point, sdk_width(size));
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        Cell cell = cell_after(node, &layout, i, used);
        if (cell.left == 0) {
            top += row;
            row = row_height(node, &layout, i);
        }
        SdkPoint corner = sdk_point(sdk_left(point) + cell.left, top);
        sdk_place(cell.item, corner, sdk_size(cell.width, row));
        paint_item(node, &layout, &cell, corner);
        paint_border(node, &cell, corner, row);
        used = cell.end;
    }
}

SdkSize table_item_measure(SdkNode node, SdkSize max) {
    (void)max;
    return sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

void table_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    (void)size;
    sdk_a11y(node, sdk_role_listitem, table_description_item_label);
    if (sdk_child_count(node) > 0) {
        sdk_a11y_name_from(sdk_child(node, 0), node, table_description_item_label);
    }
}

static const int32_t usual_figure = 9999999;
static const uint32_t trend_half = 5;
static const uint32_t icon_check = 8;
static const char trend_up[] = "up";
static const char trend_down[] = "down";
static const char status_passed[] = "passed";
static const char status_failed[] = "failed";
static const char word_sep[] = ", ";

static uint32_t figure_format(SdkNode node) {
    int32_t precision = sdk_number(node, table_statistic_precision);
    return precision > 0 ? table_less((uint32_t)precision, sdk_format_decimals_mask) : 0;
}

static bool failed(SdkNode node) {
    return sdk_number(node, table_statistic_status) == table_statistic_status_failed;
}

static bool passed(SdkNode node) {
    return sdk_number(node, table_statistic_status) == table_statistic_status_passed;
}

static uint32_t caption_room(SdkNode node, uint32_t width) {
    return sdk_text_length(node, table_statistic_title) > 0 ? sdk_height(sdk_text_size(node, table_statistic_title, sdk_style_caption, width)) : 0;
}

static bool trended(SdkNode node) {
    int32_t trend = sdk_number(node, table_statistic_trend);
    return trend == table_statistic_trend_up || trend == table_statistic_trend_down;
}

static uint32_t sign_gap(void) {
    return sdk_token(sdk_token_gap) / table_halves;
}

static uint32_t sign_room(SdkNode node) {
    return passed(node) ? sign_gap() + sdk_token(sdk_token_icon_size) : 0;
}

static uint32_t trend_room(SdkNode node) {
    return trended(node) ? sign_gap() + trend_half * table_halves : 0;
}

static bool counting(SdkNode node) {
    return sdk_text_length(node, table_statistic_since) > 0;
}

static uint32_t elapsed_text(uint32_t elapsed) {
    uint8_t text[table_elapsed_bytes];
    uint32_t length = table_format_elapsed(elapsed, text, table_elapsed_bytes);
    table_put_scratch(text, length);
    return sdk_ref_scratch;
}

static uint32_t figure_text(SdkNode node) {
    return counting(node) ? elapsed_text(sdk_elapsed_ms(node, table_statistic_since)) : sdk_figure(node, table_statistic_value, 0, figure_format(node));
}

static uint32_t figure_width(SdkNode node, uint32_t style) {
    return sdk_width(sdk_text_size(node, figure_text(node), style, 0));
}

static uint32_t sides_width(SdkNode node, uint32_t style) {
    return sdk_width(sdk_text_size(node, table_statistic_prefix, style, 0)) + sdk_width(sdk_text_size(node, table_statistic_suffix, style, 0)) +
           sign_room(node) + trend_room(node);
}

static uint32_t figure_style(SdkNode node) {
    uint32_t usual = sdk_width(sdk_value_size(usual_figure, figure_format(node), sdk_style_heading));
    uint32_t wanted = table_more(figure_width(node, sdk_style_heading), usual) + sides_width(node, sdk_style_heading);
    bool large = wanted <= sdk_room(node) && sdk_kind(sdk_parent(node)) != table_description_item;
    if (failed(node)) {
        return large ? sdk_style_heading_error : sdk_style_error;
    }
    return large ? sdk_style_heading : sdk_style_strong;
}

static uint32_t whole_width(SdkNode node, uint32_t style) {
    return figure_width(node, style) + sides_width(node, style);
}

static bool sign_below(SdkNode node, uint32_t style, uint32_t width) {
    return passed(node) && width > 0 && whole_width(node, style) - trend_room(node) > width;
}

static bool trend_below(SdkNode node, uint32_t style, uint32_t width) {
    return trended(node) && width > 0 && whole_width(node, style) > width;
}

static uint32_t below_height(SdkNode node, uint32_t style, uint32_t width) {
    if (sign_below(node, style, width)) {
        return table_more(sdk_token(sdk_token_line_height_caption), sdk_token(sdk_token_icon_size));
    }
    return trend_below(node, style, width) ? sdk_token(sdk_token_line_height_caption) : 0;
}

SdkSize table_figure_measure(SdkNode node, SdkSize max) {
    uint32_t style = figure_style(node);
    uint32_t below = below_height(node, style, sdk_width(max));
    uint32_t title = sdk_width(sdk_text_size(node, table_statistic_title, sdk_style_caption, sdk_width(max)));
    uint32_t height = caption_room(node, sdk_width(max)) + sdk_height(sdk_value_size(0, 0, style));
    return sdk_size(table_more(title, whole_width(node, style) - trend_room(node) + sdk_token(sdk_token_line_height_body)), height + below);
}

static void paint_sign(SdkNode node, SdkPoint point, uint32_t line) {
    if (passed(node)) {
        uint32_t icon = sdk_token(sdk_token_icon_size);
        SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + table_centered(line, icon));
        sdk_icon(corner, sdk_size(icon, icon), icon_check, sdk_style_body | sdk_tone_success << sdk_text_tone_shift);
    }
}

static void paint_trend(SdkNode node, SdkPoint point, uint32_t line) {
    if (trended(node)) {
        bool rises = sdk_number(node, table_statistic_trend) == table_statistic_trend_up;
        SdkPoint middle = sdk_point(sdk_left(point) + trend_half, sdk_top(point) + line / table_halves);
        table_triangle(middle, sdk_size(trend_half, trend_half), rises, sdk_token(rises ? sdk_token_color_success_text : sdk_token_color_error_text));
    }
}

static void speak_middle(SdkNode node, uint32_t *room) {
    if (counting(node)) {
        uint8_t text[table_elapsed_bytes];
        uint32_t length = table_format_elapsed(sdk_elapsed_ms(node, table_statistic_since), text, table_elapsed_bytes);
        table_speak_fit(text, length, room);
    } else {
        table_speak_slot(node, figure_text(node), room);
    }
}

static void speak_figure(SdkNode node) {
    uint32_t room = table_text_cap;
    sdk_scratch_clear();
    table_speak_slot(node, table_statistic_prefix, &room);
    speak_middle(node, &room);
    table_speak_slot(node, table_statistic_suffix, &room);
}

static void speak_trend(int32_t trend) {
    if (trend == table_statistic_trend_up) {
        table_speak_bytes(trend_up, sizeof trend_up - 1);
    } else {
        table_speak_bytes(trend_down, sizeof trend_down - 1);
    }
}

static void speak_status(SdkNode node) {
    if (passed(node)) {
        table_speak_bytes(status_passed, sizeof status_passed - 1);
    } else {
        table_speak_bytes(status_failed, sizeof status_failed - 1);
    }
}

static void describe_figure(SdkNode node) {
    int32_t trend = sdk_number(node, table_statistic_trend);
    bool has_trend = trend == table_statistic_trend_up || trend == table_statistic_trend_down;
    bool has_status = passed(node) || failed(node);
    if (!has_trend && !has_status) {
        return;
    }
    sdk_scratch_clear();
    if (has_trend) {
        speak_trend(trend);
    }
    if (has_trend && has_status) {
        table_speak_bytes(word_sep, sizeof word_sep - 1);
    }
    if (has_status) {
        speak_status(node);
    }
    sdk_a11y_description(node, sdk_ref_scratch);
}

static void expose_figure(SdkNode node) {
    sdk_a11y(node, sdk_role_text, table_statistic_title);
    speak_figure(node);
    sdk_a11y_state(node, failed(node) ? sdk_a11y_invalid : 0, sdk_ref_scratch);
    describe_figure(node);
}

static void draw_figure(SdkNode node, SdkPoint point, uint32_t ink) {
    sdk_text_draw_width(node, figure_text(node), point, ink);
    if (counting(node)) {
        sdk_wake_after(node, table_ms_per_second - sdk_elapsed_ms(node, table_statistic_since) % table_ms_per_second);
    }
}

typedef struct {
    uint32_t style;
    uint32_t width;
    uint32_t left;
    uint32_t top;
    uint32_t end;
    uint32_t line;
} FigureLine;

static void paint_marks(SdkNode node, const FigureLine *fig) {
    uint32_t below_line = sdk_token(sdk_token_line_height_caption);
    if (sign_below(node, fig->style, fig->width)) {
        uint32_t row = table_more(below_line, sdk_token(sdk_token_icon_size));
        paint_sign(node, sdk_point(fig->left, fig->top + fig->line), row);
        paint_trend(node, sdk_point(fig->left + sign_room(node), fig->top + fig->line), row);
        return;
    }
    paint_sign(node, sdk_point(fig->end + sign_gap(), fig->top), fig->line);
    if (trend_below(node, fig->style, fig->width)) {
        paint_trend(node, sdk_point(fig->left, fig->top + fig->line), below_line);
    } else {
        paint_trend(node, sdk_point(fig->end + sign_room(node) + sign_gap(), fig->top), fig->line);
    }
}

void table_figure_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t width = sdk_width(size);
    uint32_t top = sdk_top(point) + caption_room(node, width);
    uint32_t style = figure_style(node);
    uint32_t ink = style | (passed(node) ? sdk_tone_success << sdk_text_tone_shift : 0) | sdk_text_one_line | sdk_text_uncut;
    uint32_t prefix = sdk_width(sdk_text_size(node, table_statistic_prefix, style, 0));
    uint32_t digits = figure_width(node, style);
    sdk_text_draw_width(node, table_statistic_title, point, sdk_style_caption | width << sdk_text_width_shift);
    sdk_text_draw_width(node, table_statistic_prefix, sdk_point(sdk_left(point), top), ink);
    draw_figure(node, sdk_point(sdk_left(point) + prefix, top), ink);
    uint32_t suffix = sdk_width(sdk_text_size(node, table_statistic_suffix, style, 0));
    sdk_text_draw_width(node, table_statistic_suffix, sdk_point(sdk_left(point) + prefix + digits, top), ink);
    FigureLine fig = {style, width, sdk_left(point), top, sdk_left(point) + prefix + digits + suffix, sdk_height(sdk_value_size(0, 0, style))};
    paint_marks(node, &fig);
    expose_figure(node);
}
