#include "parts.h"

static const char notice_tail[] = " earlier lines dropped";
static const char more_tail[] = " more lines below";
static const char jump_text[] = "Jump to end";

static uint32_t padding(void) {
    return sdk_token(sdk_token_control_padding);
}

static void put_text(const char *text) {
    for (uint32_t i = 0; text[i] != 0 && sdk_scratch_put((uint8_t)text[i]) != 0; i++) {
    }
}

static void put_number(uint32_t value) {
    uint32_t scale = 1;
    while (value / scale >= log_decimal) {
        scale *= log_decimal;
    }
    for (; scale > 0; scale /= log_decimal) {
        (void)sdk_scratch_put('0' + value / scale % log_decimal);
    }
}

uint32_t log_more_bytes(uint32_t more) {
    uint32_t bytes = 1;
    while (more >= log_decimal) {
        more /= log_decimal;
        bytes++;
    }
    for (uint32_t i = 0; more_tail[i] != 0; i++) {
        bytes++;
    }
    return bytes;
}

uint32_t log_font_style(SdkNode node) {
    return sdk_number(node, log_log_view_font) == log_log_view_font_body ? sdk_style_body : sdk_style_code;
}

static uint32_t line_style(SdkNode node, uint32_t slot) {
    uint32_t style = log_font_style(node);
    if (style != sdk_style_code || sdk_number(node, log_log_view_diff) == 0) {
        return style;
    }
    uint32_t first = sdk_text_byte(node, slot, 0);
    if (first == '+') {
        return sdk_style_added;
    }
    return first == '-' ? sdk_style_removed : style;
}

static uint32_t lines_width(SdkNode node) {
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t bar = log_overflows(node) ? sdk_scroll_room() : 0;
    return width > bar ? width - bar : 0;
}

uint32_t log_text_width(SdkNode node) {
    uint32_t width = lines_width(node);
    uint32_t taken = log_twice * padding();
    return width > taken ? width - taken : 0;
}

enum {
    log_edge_width = 600
};

void log_view_constrain(SdkNode node, SdkSize max) {
    if (sdk_width(max) < log_edge_width) {
        sdk_edge(node);
    }
    sdk_scroller(node, sdk_axis_vertical);
    sdk_scroller(node, sdk_axis_horizontal);
}

SdkSize log_view_measure(SdkNode node, SdkSize max) {
    (void)node;
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : log_width_default;
    uint32_t most = log_line_height() * log_rows_default;
    return sdk_size(width, sdk_height(max) < most ? sdk_height(max) : most);
}

static void paint_note(SdkNode node, SdkPoint point, uint32_t row_id) {
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(sdk_left(point) + padding(), sdk_top(point)), sdk_style_caption | sdk_text_one_line);
    uint32_t entry = sdk_a11y_row(node, row_id, 0, sdk_role_text);
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, point, sdk_size(sdk_width(sdk_child_size(node)), log_line_height()));
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    }
}

static void paint_notice(SdkNode node, SdkPoint point, uint32_t before) {
    sdk_scratch_clear();
    put_number(before);
    put_text(notice_tail);
    paint_note(node, point, log_position_mask);
}

static void paint_more(SdkNode node, SdkPoint point, uint32_t more) {
    sdk_scratch_clear();
    put_number(more);
    put_text(more_tail);
    paint_note(node, point, log_more_row);
}

static void row_a11y(SdkNode node, const LogLayout *layout, uint32_t index, SdkPoint row) {
    uint32_t entry = sdk_a11y_row(node, sdk_log_dropped(node) + index, 0, sdk_role_listitem);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, row, sdk_size(sdk_width(sdk_child_size(node)), log_line_height()));
    sdk_a11y_row_text(entry, sdk_log_line(node, index));
    sdk_a11y_row_position(entry, sdk_axis_vertical, index - layout->low + 1, layout->kept - layout->low);
}

static void paint_lines(SdkNode node, SdkPoint point, const LogLayout *layout, uint32_t side) {
    uint32_t line = log_line_height();
    uint32_t slid = sdk_text_one_line | sdk_text_uncut | sdk_text_slid | side << sdk_text_width_shift;
    for (uint32_t i = 0; i < layout->rows; i++) {
        SdkPoint row = sdk_point(sdk_left(point), sdk_top(point) + line * i);
        uint32_t slot = sdk_log_line(node, layout->top + i);
        sdk_text_draw_width(node, slot, sdk_point(sdk_left(row) + padding(), sdk_top(row)), line_style(node, slot) | slid);
        row_a11y(node, layout, layout->top + i, row);
    }
}

static uint32_t jump_box(SdkNode node, SdkSize size) {
    SdkPoint point = sdk_hover_point(node);
    uint32_t hover = sdk_variant_hover;
    bool over = point != sdk_hover_none && sdk_top(point) + log_line_height() >= sdk_height(size);
    return over ? sdk_box_button | hover << sdk_variant_shift : sdk_box_button;
}

static void paint_jump(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t line = log_line_height();
    uint32_t top = sdk_height(size) > line ? sdk_top(point) + sdk_height(size) - line : sdk_top(point);
    SdkPoint row = sdk_point(sdk_left(point), top);
    sdk_rect(row, sdk_size(sdk_width(size), line), jump_box(node, size));
    sdk_drag_area(node, row, sdk_size(sdk_width(size), line));
    sdk_scratch_clear();
    put_text(jump_text);
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(sdk_left(row) + padding(), top), sdk_style_link | sdk_text_one_line);
    uint32_t entry = sdk_a11y_row(node, log_jump_row, 0, sdk_role_button);
    sdk_a11y_row_box(entry, row, sdk_size(sdk_width(size), line));
    sdk_a11y_row_text(entry, sdk_ref_scratch);
}

static void paint_body(SdkNode node, SdkPoint point, const LogLayout *layout, uint32_t side) {
    uint32_t line = log_line_height();
    SdkPoint first = sdk_point(sdk_left(point), sdk_top(point) + (layout->notice ? line : 0));
    if (layout->notice) {
        paint_notice(node, point, layout->before);
    }
    paint_lines(node, first, layout, side);
    if (layout->more) {
        SdkPoint below = sdk_point(sdk_left(first), sdk_top(first) + line * layout->rows);
        paint_more(node, below, layout->kept - (layout->top + layout->rows));
    }
}

static void paint_bars(SdkNode node, SdkPoint point, const LogLayout *layout, uint32_t widest) {
    uint32_t line = log_line_height();
    SdkSize size = sdk_child_size(node);
    SdkRows rows = {layout->top - layout->low, layout->kept - layout->last, layout->kept - layout->low};
    SdkPoint first = sdk_point(sdk_left(point), sdk_top(point) + (layout->notice ? line : 0));
    sdk_scroll_rows(node, first, sdk_size(sdk_width(size), rows.shown * line), &rows);
    uint32_t below = layout->jump ? line : 0;
    if (sdk_height(size) > below) {
        SdkRows places = {log_side(node, widest), log_text_width(node), widest};
        sdk_scroll_across(node, point, sdk_size(lines_width(node), sdk_height(size) - below), &places);
    }
}

void log_view_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t widest = 0;
    LogLayout layout = log_shown(node, &widest);
    sdk_rect(point, size, sdk_box_card);
    uint32_t covered = layout.jump && sdk_height(size) > log_line_height() ? log_line_height() : 0;
    sdk_clip(node, point, sdk_size(lines_width(node), sdk_height(size) - covered));
    paint_body(node, point, &layout, log_side(node, widest));
    sdk_clip(node, point, sdk_size(lines_width(node), sdk_height(size)));
    paint_bars(node, point, &layout, widest);
    if (layout.jump) {
        paint_jump(node, point, size);
    }
    sdk_focus(node, point, size);
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
    sdk_a11y(node, sdk_role_log, log_log_view_label);
}
