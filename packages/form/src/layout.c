#include "parts.h"

enum {
    default_label = 120,
    label_share = 4,
    mark_parts = 2,
    inline_least = 120,
    inline_text_base = 14
};

static bool is_inline(SdkNode node) {
    return sdk_number(node, form_form_layout) == form_form_layout_inline;
}

static uint32_t inline_scale(uint32_t base) {
    uint32_t font = form_more(sdk_token(sdk_token_font_size_body), inline_text_base);
    return base * font / inline_text_base;
}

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

static uint32_t summary_line(SdkNode node, FormBox box, bool draws) {
    uint32_t width = sdk_width(box.size);
    uint32_t height = form_text_lines(node, sdk_ref_scratch, sdk_style_error, width);
    if (draws) {
        sdk_text_draw_width(node, sdk_ref_scratch, box.point, sdk_style_error | width << sdk_text_width_shift);
        uint32_t entry = sdk_a11y_row(node, sdk_top(box.point), 0, sdk_role_text);
        sdk_a11y_row_box(entry, box.point, sdk_size(width, height));
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    }
    return sdk_top(box.point) + height;
}

static FormBox lower(FormBox box, uint32_t top) {
    return (FormBox){sdk_point(sdk_left(box.point), top), box.size};
}

static uint32_t walk_item_summary(SdkNode node, SdkNode item, FormBox box, bool draws) {
    uint32_t slot = hint_slot(item);
    if (slot != form_form_item_help) {
        summary_start(item);
        append_slot(item, slot);
        box = lower(box, summary_line(node, box, draws));
    }
    uint32_t notes = sdk_check_notes(field_of(item));
    for (uint32_t i = 0; i < notes; i++) {
        summary_start(item);
        (void)sdk_check_note(field_of(item), i);
        box = lower(box, summary_line(node, box, draws));
    }
    return sdk_top(box.point);
}

static uint32_t walk_summary(SdkNode node, FormBox box, bool draws) {
    for (uint32_t i = 0; sdk_number(node, form_form_summary) != 0 && i < sdk_child_count(node); i++) {
        SdkNode item = sdk_child(node, i);
        box = is_item(item) ? lower(box, walk_item_summary(node, item, box, draws)) : box;
    }
    return sdk_top(box.point);
}

static uint32_t summary_height(SdkNode node, uint32_t width) {
    uint32_t lines = walk_summary(node, (FormBox){sdk_point(0, 0), sdk_size(width, 0)}, false);
    return lines > 0 ? lines + sdk_token(sdk_token_padding) : 0;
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

static uint32_t inline_fit(SdkNode child, uint32_t form, uint32_t want) {
    if (!is_item(child)) {
        return form_less(want, form);
    }
    uint32_t least = inline_scale(inline_least);
    if (least * form_halves + sdk_token(sdk_token_gap) > form) {
        return form;
    }
    return form_less(form_more(want, least), form);
}

static uint32_t mark_width(SdkNode item) {
    return sdk_number(item, form_form_item_required) != 0 ? sdk_token(sdk_token_font_size_caption) / mark_parts * form_halves : 0;
}

static uint32_t inline_width(SdkNode child, uint32_t form) {
    uint32_t want = sdk_width(sdk_child_size(child));
    if (is_item(child) && want < form_field_width) {
        uint32_t label = sdk_width(sdk_text_size(child, form_form_item_label, sdk_style_caption, 0)) + mark_width(child);
        want = form_more(want, form_less(label, inline_scale(form_field_width)));
    }
    return inline_fit(child, form, want);
}

void form_layout_constrain(SdkNode node, SdkSize max) {
    bool side = is_inline(node);
    uint32_t form = form_fill(max, form_field_width);
    uint32_t wide = column(node, sdk_width(max));
    for (uint32_t i = 0; (side || sdk_width(max) < sdk_pack_mask) && i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t fit = inline_fit(child, form, is_item(child) ? form_field_width : form);
        sdk_constrain(child, sdk_size(side ? fit : wide, sdk_height(max)));
    }
}

static uint32_t walk_inline(SdkNode node, FormBox box, bool draws);

SdkSize form_layout_measure(SdkNode node, SdkSize max) {
    uint32_t width = form_fill(max, form_field_width);
    uint32_t height = summary_height(node, width);
    if (is_inline(node)) {
        return sdk_size(width, walk_inline(node, (FormBox){sdk_point(0, height), sdk_size(width, 0)}, false));
    }
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height += child_height(node, sdk_child(node, i), width);
    }
    return sdk_size(width, height);
}

static uint32_t inline_end(SdkNode node, uint32_t start, uint32_t form, uint32_t gap) {
    uint32_t count = sdk_child_count(node);
    uint32_t used = inline_width(sdk_child(node, start), form);
    uint32_t end = start + 1;
    while (end < count) {
        uint32_t next = inline_width(sdk_child(node, end), form);
        if (used + gap + next > form) {
            break;
        }
        used += gap + next;
        end++;
    }
    return end;
}

static void paint_label(SdkNode item, SdkPoint point, uint32_t width) {
    uint32_t dot = sdk_token(sdk_token_font_size_caption) / mark_parts;
    uint32_t shift = mark_width(item);
    if (shift > 0) {
        uint32_t middle = form_centered(sdk_token(sdk_token_line_height_caption), dot);
        sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + middle), sdk_size(dot, dot), sdk_box_button_primary);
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

typedef struct {
    uint32_t start;
    uint32_t end;
    uint32_t above;
    uint32_t form;
} InlineRow;

static uint32_t field_above(SdkNode field) {
    switch (sdk_kind(field)) {
    case form_select: return form_field_line(field, form_select_label);
    case form_auto_complete: return form_field_line(field, form_auto_complete_label);
    case form_date_range_picker: return form_field_line(field, form_date_range_picker_label);
    case form_money_input: return form_field_line(field, form_money_input_label);
    default: return 0;
    }
}

static uint32_t child_above(SdkNode node, SdkNode child, uint32_t form) {
    return is_item(child) ? above(node, child, form) + field_above(field_of(child)) : field_above(child);
}

static uint32_t inline_above(SdkNode node, uint32_t start, uint32_t end, uint32_t form) {
    uint32_t line_above = 0;
    for (uint32_t i = start; i < end; i++) {
        line_above = form_more(line_above, child_above(node, sdk_child(node, i), form));
    }
    return line_above;
}

static uint32_t inline_height(SdkNode node, InlineRow row) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t height = 0;
    for (uint32_t i = row.start; i < row.end; i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t wide = inline_width(child, row.form);
        uint32_t own = child_above(node, child, wide);
        uint32_t tall = is_item(child) ? row.above - own + item_height(node, child, wide)
                                       : row.above - own + sdk_height(sdk_child_size(child)) + gap;
        height = form_more(height, tall);
    }
    return height;
}

static void inline_paint_row(SdkNode node, InlineRow row, SdkPoint point) {
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    uint32_t gap = sdk_token(sdk_token_gap);
    for (uint32_t i = row.start; i < row.end; i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t wide = inline_width(child, row.form);
        uint32_t shift = row.above - child_above(node, child, wide);
        if (is_item(child)) {
            paint_item(node, child, sdk_point(left, top + shift), sdk_size(wide, item_height(node, child, wide)));
        } else {
            sdk_place(child, sdk_point(left, top + shift), sdk_size(wide, sdk_height(sdk_child_size(child))));
        }
        left += wide + gap;
    }
}

static uint32_t walk_inline(SdkNode node, FormBox box, bool draws) {
    uint32_t count = sdk_child_count(node);
    uint32_t form = sdk_width(box.size);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t top = sdk_top(box.point);
    for (uint32_t start = 0; start < count;) {
        uint32_t end = inline_end(node, start, form, gap);
        uint32_t line_above = inline_above(node, start, end, form);
        InlineRow row = {start, end, line_above, form};
        uint32_t line_height = inline_height(node, row);
        if (draws) {
            inline_paint_row(node, row, sdk_point(sdk_left(box.point), top));
        }
        top += line_height;
        start = end;
    }
    return top;
}

void form_layout_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t top = sdk_top(point) + summary_height(node, sdk_width(size));
    (void)walk_summary(node, (FormBox){point, size}, true);
    if (is_inline(node)) {
        (void)walk_inline(node, lower((FormBox){point, size}, top), true);
    } else {
        for (uint32_t i = 0; i < sdk_child_count(node); i++) {
            SdkNode item = sdk_child(node, i);
            uint32_t height = child_height(node, item, sdk_width(size));
            paint_child(node, item, sdk_point(sdk_left(point), top), sdk_size(sdk_width(size), height));
            top += height;
        }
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
