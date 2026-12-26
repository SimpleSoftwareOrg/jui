#include "parts.h"

static const uint8_t number_characters[] = "0123456789.-";

enum {
    first_money = 0xA2,
    last_money = 0xA5,
    first_currency = 0x20A0,
    last_currency = 0x20CF,
    minus_sign = 0x2212
};

static bool is_date(SdkNode node) {
    return sdk_kind(node) == jui_basic_date_time;
}

static uint32_t value_slot(SdkNode node) {
    return is_date(node) ? jui_basic_date_value : jui_basic_field_value;
}

static uint32_t label_slot(SdkNode node) {
    return is_date(node) ? jui_basic_date_label : jui_basic_field_label;
}

static uint32_t disabled_slot(SdkNode node) {
    return is_date(node) ? jui_basic_date_disabled : jui_basic_field_disabled;
}

static uint32_t checks_slot(SdkNode node) {
    return is_date(node) ? jui_basic_date_checks : jui_basic_field_checks;
}

static uint32_t failed_check(SdkNode node) {
    return basic_failed(node, checks_slot(node), value_slot(node));
}

static uint32_t shown_fault(SdkNode node) {
    if (!is_date(node)) {
        return basic_number_loss(node);
    }
    return basic_date_judged(node) ? basic_date_fault(node) : basic_date_fine;
}

static bool note(SdkNode node, uint32_t fault) {
    if (is_date(node)) {
        return basic_date_note(node, fault);
    }
    sdk_scratch_clear();
    const char *lost = fault == sdk_loss_cut ? "Too long: the rest was left out" : "Too long to edit here";
    basic_put_text(fault == sdk_loss_unread ? "Only digits and one point or comma" : lost);
    return true;
}

static uint32_t shown_check(SdkNode node, uint32_t fault) {
    return is_date(node) || fault == sdk_loss_none ? failed_check(node) : 0;
}

static uint32_t field_error(SdkNode node, uint32_t fault) {
    bool faultless = fault == basic_date_fine || (!is_date(node) && fault == sdk_loss_closed);
    return faultless ? basic_error(node, checks_slot(node), value_slot(node)) : sdk_variant_error;
}

static uint32_t message_slot(SdkNode node, uint32_t fault) {
    uint32_t failed = shown_check(node, fault);
    if (failed != 0) {
        return sdk_option(checks_slot(node), failed - 1, sdk_option_message);
    }
    return fault != basic_date_fine && note(node, fault) ? sdk_ref_scratch : sdk_slot_count;
}

static uint32_t message_height(SdkNode node, uint32_t width) {
    uint32_t fault = is_date(node) ? basic_date_fault(node) : basic_number_loss(node);
    if (failed_check(node) == 0 && fault == basic_date_fine) {
        return 0;
    }
    uint32_t slot = message_slot(node, shown_fault(node));
    return slot != sdk_slot_count ? basic_note_height(node, slot, width) : sdk_token(sdk_token_line_height_caption);
}

static int32_t kind_of_text(SdkNode node) {
    return is_date(node) ? jui_basic_field_short : sdk_number(node, jui_basic_field_variant);
}

static bool locked_text(SdkNode node, uint32_t fault) {
    bool set = !is_date(node) && (sdk_number(node, jui_basic_field_read_only) != 0 || fault == sdk_loss_closed);
    return set || sdk_writes(node, value_slot(node)) == 0;
}

static uint32_t editor_flags(SdkNode node, uint32_t fault) {
    int32_t kind = kind_of_text(node);
    uint32_t masked = kind == jui_basic_field_obscured ? sdk_editor_masked : 0;
    if (sdk_focused(node) == 0) {
        return masked;
    }
    uint32_t off = (sdk_disabled(node) != 0 ? sdk_editor_disabled : 0) | (locked_text(node, fault) ? sdk_editor_read_only : 0);
    if (is_date(node)) {
        return off | basic_date_keyboard(node);
    }
    uint32_t number = kind == jui_basic_field_number ? sdk_editor_number | sdk_editor_decimal : 0;
    int32_t limit = sdk_number(node, jui_basic_field_max_length);
    uint32_t most = limit > 0 && limit < basic_field_limit_cap ? (uint32_t)limit : 0;
    return off | masked | number | most << sdk_editor_limit_shift;
}

static uint32_t label_height(SdkNode node) {
    if (sdk_text_length(node, label_slot(node)) == 0) {
        return 0;
    }
    return sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap);
}

static uint32_t value_style(SdkNode node) {
    int32_t kind = kind_of_text(node);
    uint32_t line = kind == jui_basic_field_long ? 0 : sdk_text_one_line;
    return (kind == jui_basic_field_obscured ? sdk_style_body | sdk_text_masked : sdk_style_body) | line;
}

static uint32_t text_inset(void) {
    return basic_centered(sdk_token(sdk_token_control_height), sdk_token(sdk_token_line_height_body));
}

static uint32_t inner_width(SdkSize box) {
    uint32_t sides = sdk_token(sdk_token_control_padding) * basic_halves;
    return sdk_width(box) > sides ? sdk_width(box) - sides : 0;
}

static uint32_t last_line(SdkNode node) {
    uint32_t length = sdk_text_copy(node, jui_basic_field_value, 0);
    bool empty = length > 0 && sdk_text_byte(node, jui_basic_field_value, length - 1) == '\n';
    return empty ? sdk_token(sdk_token_line_height_body) : 0;
}

static uint32_t box_height(SdkNode node, uint32_t width) {
    uint32_t control = sdk_token(sdk_token_control_height);
    uint32_t style = value_style(node);
    if ((style & sdk_text_one_line) != 0) {
        return control;
    }
    SdkSize wrapped = sdk_text_size(node, jui_basic_field_value, style, inner_width(sdk_size(width, control)));
    uint32_t text = sdk_height(wrapped) + last_line(node) + text_inset() * basic_halves;
    return text > control ? text : control;
}

SdkSize basic_field_measure(SdkNode node, SdkSize max) {
    basic_mark_disabled(node, disabled_slot(node));
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : basic_field_width;
    return sdk_size(width, label_height(node) + box_height(node, width) + message_height(node, width));
}

static SdkPoint text_origin(SdkPoint field) {
    return sdk_point(sdk_left(field) + sdk_token(sdk_token_control_padding), sdk_top(field) + text_inset());
}

static SdkPoint moved(SdkPoint origin, SdkPoint offset) {
    return sdk_point(sdk_left(origin) + sdk_left(offset), sdk_top(origin) + sdk_top(offset));
}

static void select_line(SdkPoint origin, SdkPoint from, uint32_t right) {
    uint32_t span = right > sdk_left(from) ? right - sdk_left(from) : 0;
    sdk_rect(moved(origin, from), sdk_size(span, sdk_token(sdk_token_line_height_body)), sdk_box_selection);
}

static void paint_selection(SdkPoint origin, SdkPoint first, SdkPoint last, uint32_t right) {
    uint32_t line = sdk_token(sdk_token_line_height_body);
    if (sdk_top(first) == sdk_top(last)) {
        select_line(origin, first, sdk_left(last));
        return;
    }
    select_line(origin, first, right);
    for (uint32_t top = sdk_top(first) + line; top < sdk_top(last); top += line) {
        select_line(origin, sdk_point(0, top), right);
    }
    select_line(origin, sdk_point(0, sdk_top(last)), sdk_left(last));
}

SdkPoint basic_editor_marked(SdkNode node, uint32_t slot, uint32_t style, SdkPoint origin) {
    uint32_t caret = sdk_text_edit(node, slot, sdk_edit_caret, 0);
    uint32_t anchor = sdk_text_edit(node, slot, sdk_edit_anchor, 0);
    SdkPoint caret_at = sdk_text_point(node, slot, style, caret);
    SdkPoint anchor_at = anchor == caret ? caret_at : sdk_text_point(node, slot, style, anchor);
    if (anchor != caret) {
        uint32_t right = inner_width(sdk_child_size(node));
        paint_selection(origin, anchor < caret ? anchor_at : caret_at, anchor < caret ? caret_at : anchor_at, right);
    }
    return moved(origin, caret_at);
}

void basic_editor_caret(SdkPoint caret) {
    sdk_rect(caret, sdk_size(sdk_token(sdk_token_caret_width), sdk_token(sdk_token_line_height_body)), sdk_box_caret);
}

static bool append_slot(SdkNode node, uint32_t slot, bool after) {
    uint32_t byte = sdk_text_byte(node, slot, 0);
    if (byte == sdk_byte_end) {
        return after;
    }
    if (after) {
        basic_put_text(". ");
    }
    for (uint32_t i = 1; byte != sdk_byte_end && sdk_scratch_put(byte) != 0; i++) {
        byte = sdk_text_byte(node, slot, i);
    }
    return true;
}

static void describe(SdkNode node, uint32_t shown) {
    uint32_t failed = shown_check(node, shown);
    uint32_t fault = failed == 0 ? shown : basic_date_fine;
    sdk_scratch_clear();
    bool spoken = (is_date(node) || fault != basic_date_fine) && note(node, fault);
    if (failed != 0) {
        spoken = append_slot(node, sdk_option(checks_slot(node), failed - 1, sdk_option_message), spoken);
    }
    if (!is_date(node) && sdk_text_length(node, value_slot(node)) == 0) {
        spoken = append_slot(node, jui_basic_field_placeholder, spoken);
    }
    if (spoken) {
        sdk_a11y_hint(node, 0, node, sdk_ref_scratch);
    }
}

static uint32_t shown_value_slot(SdkNode node) {
    return is_date(node) && sdk_focused(node) == 0 && basic_date_worded(node) ? sdk_ref_scratch : value_slot(node);
}

static void field_semantics(SdkNode node, uint32_t fault) {
    sdk_a11y(node, is_date(node) ? sdk_role_date_time : sdk_role_textbox, label_slot(node));
    int32_t kind = kind_of_text(node);
    uint32_t lines = kind == jui_basic_field_long ? sdk_a11y_multiline : 0;
    lines |= field_error(node, fault) != 0 ? sdk_a11y_invalid : 0;
    lines |= locked_text(node, fault) ? sdk_a11y_read_only : 0;
    lines |= kind == jui_basic_field_obscured ? sdk_a11y_protected : 0;
    sdk_a11y_state(node, lines, kind == jui_basic_field_obscured ? sdk_slot_count : shown_value_slot(node));
    describe(node, fault);
}

static void paint_value(SdkNode node, SdkPoint origin) {
    bool empty = sdk_text_length(node, value_slot(node)) == 0;
    if (!empty || sdk_focused(node) != 0) {
        sdk_text_draw(node, shown_value_slot(node), origin, value_style(node));
    }
    if (!empty) {
        return;
    }
    if (!is_date(node)) {
        sdk_text_draw(node, jui_basic_field_placeholder, origin, sdk_style_placeholder | sdk_text_one_line);
    } else if (basic_date_note(node, basic_date_fine)) {
        sdk_text_draw(node, sdk_ref_scratch, origin, sdk_style_placeholder | sdk_text_one_line);
    }
}

static uint32_t box_variant(SdkNode node, bool focused, uint32_t fault) {
    bool hovered = sdk_hovered(node) != 0 && !locked_text(node, fault);
    uint32_t state = (focused ? sdk_variant_focused : 0) | (hovered ? sdk_variant_hover : 0);
    return sdk_box_field | (state | field_error(node, fault)) << sdk_variant_shift;
}

static void paint_message(SdkNode node, SdkPoint field, SdkSize box, uint32_t fault) {
    uint32_t slot = message_slot(node, fault);
    if (slot != sdk_slot_count) {
        SdkPoint below = sdk_point(sdk_left(field), sdk_top(field) + sdk_height(box));
        basic_note_draw(node, slot, below, sdk_width(box));
    }
}

static uint32_t paint_box(SdkNode node, SdkPoint field, SdkSize box, bool focused) {
    uint32_t fault = shown_fault(node);
    sdk_rect(field, box, box_variant(node, focused, fault) | sdk_rect_eases);
    paint_message(node, field, box, fault);
    return fault;
}

static void paint_caret(SdkNode node, uint32_t flags, SdkPoint origin) {
    SdkPoint caret = basic_editor_marked(node, value_slot(node), value_style(node), origin);
    if ((flags & sdk_editor_read_only) == 0) {
        basic_editor_caret(caret);
    }
}

void basic_field_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t above = label_height(node);
    SdkPoint field = sdk_point(sdk_left(point), sdk_top(point) + above);
    SdkSize box = sdk_size(sdk_width(size), box_height(node, sdk_width(size)));
    bool focused = sdk_focused(node) != 0;
    basic_disable(node);
    if (above > 0) {
        sdk_text_draw(node, label_slot(node), point, sdk_style_caption | sdk_text_one_line);
    }
    uint32_t fault = paint_box(node, field, box, focused);
    sdk_clip(node, field, box);
    uint32_t flags = editor_flags(node, fault);
    sdk_text_editor(node, value_slot(node), flags);
    paint_value(node, text_origin(field));
    if (focused && sdk_disabled(node) == 0) {
        paint_caret(node, flags, text_origin(field));
    }
    sdk_focus(node, field, box);
    field_semantics(node, fault);
}

static bool listed(const uint8_t *characters, uint32_t count, uint32_t code_point) {
    bool found = false;
    for (uint32_t i = 0; i + 1 < count; i++) {
        found = found || characters[i] == code_point;
    }
    return found;
}

static bool beside_number(uint32_t code_point) {
    bool money = (code_point >= first_money && code_point <= last_money) || (code_point >= first_currency && code_point <= last_currency);
    return code_point == ' ' || code_point == '$' || money;
}

static uint32_t typed_number(SdkNode node, uint32_t slot, uint32_t code_point) {
    if (beside_number(code_point)) {
        return 1;
    }
    uint32_t sign = code_point == ',' ? '.' : code_point == minus_sign ? '-' : code_point;
    bool part = listed(number_characters, sizeof number_characters, sign);
    return part && sdk_text_edit(node, slot, sdk_edit_insert, sign) != sdk_node_none ? 1 : 0;
}

uint32_t basic_editor_press(SdkNode node, uint32_t slot, uint32_t style, SdkPoint where) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t above = text_inset();
    uint32_t left = sdk_left(where) > padding ? sdk_left(where) - padding : 0;
    uint32_t top = sdk_top(where) > above ? sdk_top(where) - above : 0;
    uint32_t index = sdk_text_hit(node, slot, style, sdk_point(left, top));
    uint32_t caret = sdk_text_edit(node, slot, sdk_edit_caret_to, index);
    return caret != sdk_node_none ? 1 : 0;
}

static uint32_t typed(SdkNode node, uint32_t slot, uint32_t code_point) {
    if (kind_of_text(node) == jui_basic_field_number) {
        return typed_number(node, slot, code_point);
    }
    if (sdk_text_edit(node, slot, sdk_edit_insert, code_point) == sdk_node_none) {
        return 0;
    }
    if (is_date(node)) {
        basic_date_from_typed(node);
    }
    return 1;
}

uint32_t basic_field_event(SdkNode node, uint32_t kind, uint32_t argument) {
    uint32_t slot = value_slot(node);
    if (kind == sdk_event_press) {
        bool words = is_date(node) && sdk_text_edit(node, slot, sdk_edit_caret, 0) == 0 && basic_date_worded(node);
        uint32_t used = basic_editor_press(node, slot, value_style(node), argument);
        if (words) {
            sdk_text_edit(node, slot, sdk_edit_caret_to, sdk_byte_end);
        }
        return used;
    }
    if (kind == sdk_event_text) {
        return typed(node, slot, argument);
    }
    return 0;
}
