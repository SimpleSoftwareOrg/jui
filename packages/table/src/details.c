#include "parts.h"

enum {
    default_columns = 3,
    details_width = 480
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

static uint32_t cell_height(SdkNode node, SdkNode item) {
    uint32_t label = sdk_token(sdk_token_line_height_caption);
    uint32_t value = table_more(sdk_height(sdk_child_size(item)), sdk_token(sdk_token_line_height_body));
    uint32_t padding = sdk_token(sdk_token_gap) * table_halves;
    return (stacked(node) ? label + value : table_more(label, value)) + padding;
}

static uint32_t heading(SdkNode node) {
    if (sdk_text_length(node, table_descriptions_title) == 0) {
        return 0;
    }
    return sdk_token(sdk_token_line_height_body) + sdk_token(sdk_token_gap) * table_halves;
}

SdkSize table_details_measure(SdkNode node, SdkSize max) {
    uint32_t columns = column_count(node);
    uint32_t used = 0;
    uint32_t height = heading(node);
    uint32_t row = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode item = sdk_child(node, i);
        uint32_t span = span_of(item, columns);
        if (used + span > columns) {
            height += row;
            used = 0;
            row = 0;
        }
        used += span;
        row = table_more(row, cell_height(node, item));
    }
    return sdk_size(table_fill(max, details_width), height + row);
}

static uint32_t label_room(SdkNode node, SdkNode item, uint32_t width) {
    if (stacked(node)) {
        return 0;
    }
    uint32_t label = table_less(table_label_width, width / table_halves);
    uint32_t value = sdk_child_count(item) > 0 ? sdk_width(sdk_child_size(sdk_child(item, 0))) : 0;
    uint32_t own = sdk_width(sdk_text_size(item, table_description_item_label, sdk_style_caption, 0)) + sdk_token(sdk_token_gap);
    uint32_t spare = width > value ? width - value : 0;
    return table_more(table_less(label, spare), table_less(own, label));
}

static void paint_item(SdkNode node, SdkNode item, SdkPoint cell, SdkSize size) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t label = label_room(node, item, sdk_width(size));
    uint32_t below = stacked(node) ? sdk_token(sdk_token_line_height_caption) : 0;
    sdk_place(item, cell, size);
    sdk_text_draw(item, table_description_item_label, sdk_point(sdk_left(cell), sdk_top(cell) + gap), sdk_style_caption);
    if (sdk_child_count(item) > 0) {
        SdkNode value = sdk_child(item, 0);
        SdkPoint corner = sdk_point(sdk_left(cell) + label, sdk_top(cell) + gap + below);
        sdk_place(value, corner, sdk_size(sdk_width(size) > label ? sdk_width(size) - label : 0, sdk_height(sdk_child_size(value))));
    }
    if (sdk_number(node, table_descriptions_bordered) != 0) {
        uint32_t thin = sdk_token(sdk_token_divider_thickness);
        sdk_rect(sdk_point(sdk_left(cell), sdk_top(cell) + sdk_height(size) - thin), sdk_size(sdk_width(size), thin), sdk_box_divider);
    }
}

static uint32_t row_height(SdkNode node, uint32_t first, uint32_t columns) {
    uint32_t used = 0;
    uint32_t height = 0;
    for (uint32_t i = first; i < sdk_child_count(node) && used + span_of(sdk_child(node, i), columns) <= columns; i++) {
        used += span_of(sdk_child(node, i), columns);
        height = table_more(height, cell_height(node, sdk_child(node, i)));
    }
    return height;
}

static bool row_ends(SdkNode node, uint32_t index, uint32_t used, uint32_t columns) {
    return index + 1 >= sdk_child_count(node) || used + span_of(sdk_child(node, index + 1), columns) > columns;
}

void table_details_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t columns = column_count(node);
    uint32_t unit = sdk_width(size) / columns;
    uint32_t used = 0;
    uint32_t top = sdk_top(point) + heading(node);
    uint32_t row = row_height(node, 0, columns);
    sdk_text_draw(node, table_descriptions_title, point, sdk_style_strong);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        uint32_t span = span_of(sdk_child(node, i), columns);
        if (used + span > columns) {
            top += row;
            row = row_height(node, i, columns);
            used = 0;
        }
        uint32_t width = row_ends(node, i, used + span, columns) ? sdk_width(size) - unit * used : unit * span;
        paint_item(node, sdk_child(node, i), sdk_point(sdk_left(point) + unit * used, top), sdk_size(width, row));
        used += span;
    }
    sdk_a11y(node, sdk_role_list, table_descriptions_title);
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

static const char trend_up[] = "up";
static const char trend_down[] = "down";

static uint32_t figure_format(SdkNode node) {
    int32_t precision = sdk_number(node, table_statistic_precision);
    return precision > 0 ? table_less((uint32_t)precision, sdk_format_decimals_mask) : 0;
}

static uint32_t figure_style(SdkNode node) {
    return sdk_number(node, table_statistic_status) == table_statistic_status_failed ? sdk_style_error : sdk_style_strong;
}

static uint32_t caption_room(SdkNode node) {
    return sdk_text_length(node, table_statistic_title) > 0 ? sdk_token(sdk_token_line_height_caption) : 0;
}

static bool trended(SdkNode node) {
    int32_t trend = sdk_number(node, table_statistic_trend);
    return trend == table_statistic_trend_up || trend == table_statistic_trend_down;
}

static uint32_t trend_gap(SdkNode node) {
    return trended(node) ? sdk_token(sdk_token_gap) / table_halves : 0;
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

static uint32_t figure_width(SdkNode node) {
    if (counting(node)) {
        uint32_t text = elapsed_text(sdk_elapsed_ms(node, table_statistic_since));
        return sdk_width(sdk_text_size(node, text, figure_style(node), 0));
    }
    return sdk_width(sdk_value_size(sdk_number(node, table_statistic_value), figure_format(node), figure_style(node)));
}

SdkSize table_figure_measure(SdkNode node, SdkSize max) {
    uint32_t style = figure_style(node);
    uint32_t sides = sdk_width(sdk_text_size(node, table_statistic_prefix, style, 0)) +
                     sdk_width(sdk_text_size(node, table_statistic_suffix, style, 0));
    uint32_t mark = sdk_token(sdk_token_line_height_body);
    uint32_t title = sdk_width(sdk_text_size(node, table_statistic_title, sdk_style_caption, 0));
    uint32_t height = caption_room(node) + sdk_token(sdk_token_line_height_body);
    (void)max;
    return sdk_size(table_more(title, figure_width(node) + sides + trend_gap(node) + mark), height);
}

static void paint_trend(SdkNode node, SdkPoint point, uint32_t line) {
    int32_t trend = sdk_number(node, table_statistic_trend);
    if (trend == table_statistic_trend_up || trend == table_statistic_trend_down) {
        table_triangle(sdk_point(sdk_left(point) + trend_gap(node) + line / table_halves, sdk_top(point) + line / table_halves), line / table_halves,
                       trend == table_statistic_trend_up, sdk_token(sdk_token_color_primary));
    }
}

static void speak_elapsed(SdkNode node) {
    uint8_t text[table_elapsed_bytes];
    uint32_t length = table_format_elapsed(sdk_elapsed_ms(node, table_statistic_since), text, table_elapsed_bytes);
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(text[i]);
    }
}

static void speak_figure(SdkNode node) {
    sdk_scratch_clear();
    table_speak_slot(node, table_statistic_prefix);
    if (counting(node)) {
        speak_elapsed(node);
    } else {
        table_speak_figure(sdk_number(node, table_statistic_value), figure_format(node));
    }
    table_speak_slot(node, table_statistic_suffix);
}

static void expose_figure(SdkNode node) {
    sdk_a11y(node, sdk_role_text, table_statistic_title);
    speak_figure(node);
    sdk_a11y_state(node, figure_style(node) == sdk_style_error ? sdk_a11y_invalid : 0, sdk_ref_scratch);
    int32_t trend = sdk_number(node, table_statistic_trend);
    if (trend == table_statistic_trend_up || trend == table_statistic_trend_down) {
        sdk_scratch_clear();
        if (trend == table_statistic_trend_up) {
            table_speak_bytes(trend_up, sizeof trend_up - 1);
        } else {
            table_speak_bytes(trend_down, sizeof trend_down - 1);
        }
        sdk_a11y_description(node, sdk_ref_scratch);
    }
}

static void draw_figure(SdkNode node, SdkPoint point) {
    if (!counting(node)) {
        sdk_value_draw(sdk_number(node, table_statistic_value), figure_format(node), point, figure_style(node));
        return;
    }
    uint32_t elapsed = sdk_elapsed_ms(node, table_statistic_since);
    sdk_text_draw(node, elapsed_text(elapsed), point, figure_style(node));
    sdk_wake_after(node, table_ms_per_second - elapsed % table_ms_per_second);
}

void table_figure_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t top = sdk_top(point) + caption_room(node);
    uint32_t style = figure_style(node);
    uint32_t prefix = sdk_width(sdk_text_size(node, table_statistic_prefix, style, 0));
    uint32_t digits = figure_width(node);
    (void)size;
    sdk_text_draw(node, table_statistic_title, point, sdk_style_caption);
    sdk_text_draw(node, table_statistic_prefix, sdk_point(sdk_left(point), top), style);
    draw_figure(node, sdk_point(sdk_left(point) + prefix, top));
    uint32_t suffix = sdk_width(sdk_text_size(node, table_statistic_suffix, style, 0));
    sdk_text_draw(node, table_statistic_suffix, sdk_point(sdk_left(point) + prefix + digits, top), style);
    paint_trend(node, sdk_point(sdk_left(point) + prefix + digits + suffix, top), line);
    expose_figure(node);
}
