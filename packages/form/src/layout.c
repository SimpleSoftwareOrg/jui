#include "parts.h"

enum {
    default_label = 120,
    label_share = 4,
    mark_parts = 2
};

static uint32_t label_width(SdkNode node, uint32_t form) {
    if (sdk_number(node, form_form_layout) != form_form_layout_horizontal && sdk_number(node, form_form_layout) != 0) {
        return 0;
    }
    int32_t width = sdk_number(node, form_form_label_width);
    uint32_t label = width > 0 ? (uint32_t)width : default_label;
    return form / label_share < label ? 0 : label;
}

static bool is_item(SdkNode child) {
    return sdk_kind(child) == form_form_item;
}

static SdkNode field_of(SdkNode item) {
    return sdk_child_count(item) > 0 ? sdk_child(item, 0) : sdk_node_none;
}

static bool missing(SdkNode item) {
    return sdk_missing(field_of(item), item, form_form_item_required) != 0;
}

static uint32_t hint_slot(SdkNode item) {
    SdkNode field = field_of(item);
    bool lacking = missing(item);
    bool failed = sdk_text_length(item, form_form_item_error) > 0 && sdk_changed(item) == 0 && sdk_changed(field) == 0;
    if ((!lacking && !failed) || sdk_check_notes(field) != 0) {
        return form_form_item_help;
    }
    return failed ? form_form_item_error : sdk_ref_required;
}

static uint32_t hint_style(uint32_t slot) {
    return slot != form_form_item_help ? sdk_style_error : sdk_style_caption;
}

static uint32_t column(SdkNode node, uint32_t width) {
    uint32_t label = label_width(node, width);
    return width > label ? width - label : 0;
}

static uint32_t text_height(SdkNode item, uint32_t slot, uint32_t style, uint32_t width) {
    return sdk_text_length(item, slot) > 0 ? sdk_height(sdk_text_size(item, slot, style, width)) : 0;
}

static uint32_t item_lines(SdkNode item) {
    return (hint_slot(item) != form_form_item_help ? 1 : 0) + sdk_check_notes(field_of(item));
}

static uint32_t summary_lines(SdkNode node) {
    uint32_t lines = 0;
    for (uint32_t i = 0; sdk_number(node, form_form_summary) != 0 && i < sdk_child_count(node); i++) {
        lines += is_item(sdk_child(node, i)) ? item_lines(sdk_child(node, i)) : 0;
    }
    return lines;
}

static uint32_t summary_height(SdkNode node) {
    uint32_t lines = summary_lines(node);
    return lines > 0 ? lines * sdk_token(sdk_token_line_height_body) + sdk_token(sdk_token_padding) : 0;
}

static void append_slot(SdkNode node, uint32_t slot) {
    for (uint32_t i = 0;; i++) {
        uint32_t byte = sdk_text_byte(node, slot, i);
        if (byte == sdk_byte_end || sdk_scratch_put(byte) == 0) {
            return;
        }
    }
}

static void summary_start(SdkNode item) {
    sdk_scratch_clear();
    append_slot(item, form_form_item_label);
    (void)sdk_scratch_put(':');
    (void)sdk_scratch_put(' ');
}

static uint32_t summary_line(SdkNode node, SdkPoint point, uint32_t top) {
    uint32_t line = sdk_token(sdk_token_line_height_body);
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(sdk_left(point), top), sdk_style_error | sdk_text_one_line);
    uint32_t entry = sdk_a11y_row(node, top, 0, sdk_role_text);
    sdk_a11y_row_box(entry, sdk_point(sdk_left(point), top), sdk_size(sdk_width(sdk_child_size(node)), line));
    sdk_a11y_row_text(entry, sdk_ref_scratch);
    return top + line;
}

static uint32_t paint_item_summary(SdkNode node, SdkNode item, SdkPoint point, uint32_t top) {
    uint32_t slot = hint_slot(item);
    if (slot != form_form_item_help) {
        summary_start(item);
        append_slot(item, slot);
        top = summary_line(node, point, top);
    }
    uint32_t notes = sdk_check_notes(field_of(item));
    for (uint32_t i = 0; i < notes; i++) {
        summary_start(item);
        (void)sdk_check_note(field_of(item), i);
        top = summary_line(node, point, top);
    }
    return top;
}

static void paint_summary(SdkNode node, SdkPoint point) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; sdk_number(node, form_form_summary) != 0 && i < sdk_child_count(node); i++) {
        top = is_item(sdk_child(node, i)) ? paint_item_summary(node, sdk_child(node, i), point, top) : top;
    }
}

static uint32_t above(SdkNode node, SdkNode item, uint32_t form) {
    bool named = sdk_text_length(item, form_form_item_label) > 0 || sdk_number(item, form_form_item_required) != 0;
    return named && label_width(node, form) == 0 ? sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap) : 0;
}

static uint32_t item_height(SdkNode node, SdkNode item, uint32_t width) {
    uint32_t field = sdk_child_count(item) > 0 ? sdk_height(sdk_child_size(sdk_child(item, 0))) : 0;
    uint32_t inner = column(node, width);
    uint32_t gap = label_width(node, width) == 0 ? sdk_token(sdk_token_gap) : 0;
    uint32_t line = sdk_token(sdk_token_line_height_body) + sdk_token(sdk_token_gap) / form_halves;
    uint32_t apart = form_more(sdk_token(sdk_token_padding) + gap, line);
    uint32_t help = text_height(item, form_form_item_help, sdk_style_caption, inner);
    uint32_t spare = help + apart;
    uint32_t own = sdk_check_notes(field_of(item)) > 0 ? sdk_token(sdk_token_line_height_caption) : 0;
    uint32_t kept = own > 0 ? 0 : text_height(item, form_form_item_error, sdk_style_error, inner);
    uint32_t lacking = own == 0 && missing(item) ? text_height(item, sdk_ref_required, sdk_style_error, inner) : 0;
    uint32_t message = form_more(kept, form_more(help, lacking));
    uint32_t below = own + message <= spare ? spare - own : message + sdk_token(sdk_token_gap);
    return above(node, item, width) + form_more(field, sdk_token(sdk_token_line_height_body)) + below;
}

static uint32_t child_height(SdkNode node, SdkNode child, uint32_t width) {
    return is_item(child) ? item_height(node, child, width) : sdk_height(sdk_child_size(child)) + sdk_token(sdk_token_padding);
}

void form_layout_constrain(SdkNode node, SdkSize max) {
    for (uint32_t i = 0; sdk_width(max) < sdk_pack_mask && i < sdk_child_count(node); i++) {
        sdk_constrain(sdk_child(node, i), sdk_size(column(node, sdk_width(max)), sdk_height(max)));
    }
}

SdkSize form_layout_measure(SdkNode node, SdkSize max) {
    uint32_t width = form_fill(max, form_field_width);
    uint32_t height = summary_height(node);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height += child_height(node, sdk_child(node, i), width);
    }
    return sdk_size(width, height);
}

static void paint_label(SdkNode item, SdkPoint point, uint32_t width) {
    uint32_t dot = sdk_token(sdk_token_font_size_caption) / mark_parts;
    uint32_t shift = 0;
    if (sdk_number(item, form_form_item_required) != 0) {
        uint32_t middle = form_centered(sdk_token(sdk_token_line_height_caption), dot);
        sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + middle), sdk_size(dot, dot), sdk_box_button_primary);
        shift = dot * form_halves;
    }
    uint32_t inner = width > shift ? width - shift : 0;
    SdkPoint start = sdk_point(sdk_left(point) + shift, sdk_top(point));
    sdk_text_draw_width(item, form_form_item_label, start, sdk_style_caption | sdk_text_one_line | inner << sdk_text_width_shift);
}

static void paint_item(SdkNode node, SdkNode item, SdkPoint point, SdkSize size) {
    uint32_t label = label_width(node, sdk_width(size));
    uint32_t top = sdk_top(point) + above(node, item, sdk_width(size));
    uint32_t field = 0;
    sdk_place(item, point, size);
    paint_label(item, point, label > 0 ? label : sdk_width(size));
    if (sdk_child_count(item) > 0) {
        SdkNode child = sdk_child(item, 0);
        field = sdk_height(sdk_child_size(child));
        sdk_place(child, sdk_point(sdk_left(point) + label, top), sdk_size(sdk_width(size) > label ? sdk_width(size) - label : 0, field));
    }
    SdkPoint hint = sdk_point(sdk_left(point) + label, top + form_more(field, sdk_token(sdk_token_line_height_body)));
    uint32_t slot = hint_slot(item);
    sdk_text_draw_width(item, slot, hint, hint_style(slot) | column(node, sdk_width(size)) << sdk_text_width_shift);
}

static void paint_child(SdkNode node, SdkNode child, SdkPoint point, SdkSize size) {
    if (is_item(child)) {
        paint_item(node, child, point, size);
        return;
    }
    SdkPoint start = sdk_point(sdk_left(point) + label_width(node, sdk_width(size)), sdk_top(point));
    sdk_place(child, start, sdk_size(column(node, sdk_width(size)), sdk_height(sdk_child_size(child))));
}

void form_layout_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t top = sdk_top(point) + summary_height(node);
    paint_summary(node, point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode item = sdk_child(node, i);
        uint32_t height = child_height(node, item, sdk_width(size));
        paint_child(node, item, sdk_point(sdk_left(point), top), sdk_size(sdk_width(size), height));
        top += height;
    }
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

static bool standalone(SdkNode node) {
    SdkNode parent = sdk_parent(node);
    return parent == sdk_node_none || sdk_kind(parent) != form_form;
}

SdkSize form_item_measure(SdkNode node, SdkSize max) {
    (void)max;
    if (sdk_child_count(node) == 0) {
        return 0;
    }
    SdkSize child = sdk_child_size(sdk_child(node, 0));
    if (!standalone(node)) {
        return child;
    }
    uint32_t slot = hint_slot(node);
    return sdk_size(sdk_width(child), sdk_height(child) + text_height(node, slot, hint_style(slot), sdk_width(child)));
}

void form_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_child_count(node) > 0) {
        SdkNode child = sdk_child(node, 0);
        uint32_t slot = hint_slot(node);
        uint32_t flags = (sdk_number(node, form_form_item_required) != 0 ? sdk_a11y_required : 0) | (slot != form_form_item_help ? sdk_a11y_invalid : 0);
        if (standalone(node)) {
            uint32_t height = sdk_height(sdk_child_size(child));
            sdk_place(child, point, sdk_size(sdk_width(size), height));
            sdk_text_draw_width(node, slot, sdk_point(sdk_left(point), sdk_top(point) + height), hint_style(slot) | sdk_width(size) << sdk_text_width_shift);
        }
        sdk_a11y_name_from(child, node, form_form_item_label);
        sdk_a11y_hint(child, flags, node, slot);
    }
    sdk_a11y(node, sdk_role_group, form_form_item_label);
}
