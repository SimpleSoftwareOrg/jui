#include "parts.h"

_Static_assert(jui_basic_date_disabled == jui_basic_field_disabled, "disabled slots match");
_Static_assert(jui_basic_date_checks == jui_basic_field_checks, "checks slots match");
_Static_assert(jui_basic_text_field == 7, "text field kind matches sdk_label_space");
_Static_assert(jui_basic_slider == 11, "slider kind matches sdk_label_space");
_Static_assert(jui_basic_date_time == 12, "date time kind matches sdk_label_space");
_Static_assert(jui_basic_choice_picker == 13, "choice picker kind matches sdk_label_space");
_Static_assert(jui_basic_field_label == 0 && jui_basic_slider_label == 0 && jui_basic_choice_label == 0, "label slot 0 matches sdk_label_space");
_Static_assert(jui_basic_date_label == 5, "date label slot matches sdk_label_space");

static bool is_date(SdkNode node) {
    return sdk_kind(node) == jui_basic_date_time;
}

static uint32_t value_slot(bool date) {
    return date ? jui_basic_date_value : jui_basic_field_value;
}

static uint32_t label_slot(bool date) {
    return date ? jui_basic_date_label : jui_basic_field_label;
}

static uint32_t failed_check(SdkNode node, bool date) {
    return basic_failed(node, jui_basic_field_checks, value_slot(date));
}

static uint32_t shown_fault(SdkNode node, bool date) {
    if (!date) {
        return basic_number_loss(node);
    }
    return basic_date_judged(node) ? basic_date_fault(node) : basic_date_fine;
}

static bool note(SdkNode node, bool date, uint32_t fault) {
    if (date) {
        return basic_date_note(node, fault);
    }
    sdk_scratch_clear();
    const char *lost = fault == sdk_loss_cut ? "Too long: the rest was left out" : "Too long to edit here";
    basic_put_text(fault == sdk_loss_unread ? "Only digits and one point or comma" : lost);
    return true;
}

static uint32_t shown_check(SdkNode node, bool date, uint32_t fault) {
    return date || fault == sdk_loss_none ? failed_check(node, date) : 0;
}

static uint32_t field_error(SdkNode node, bool date, uint32_t fault) {
    bool faultless = fault == basic_date_fine || (!date && fault == sdk_loss_closed);
    return faultless ? basic_error(node, jui_basic_field_checks, value_slot(date)) : sdk_variant_error;
}

static uint32_t message_slot(SdkNode node, bool date, uint32_t fault) {
    uint32_t failed = shown_check(node, date, fault);
    if (failed != 0) {
        return sdk_option(jui_basic_field_checks, failed - 1, sdk_option_message);
    }
    return fault != basic_date_fine && note(node, date, fault) ? sdk_ref_scratch : sdk_slot_count;
}

static uint32_t message_height(SdkNode node, bool date, uint32_t width) {
    uint32_t fault = date ? basic_date_fault(node) : basic_number_loss(node);
    if (failed_check(node, date) == 0 && fault == basic_date_fine) {
        return 0;
    }
    uint32_t slot = message_slot(node, date, shown_fault(node, date));
    return slot != sdk_slot_count ? basic_note_height(node, slot, width) : sdk_token(sdk_token_line_height_caption);
}

static int32_t kind_of_text(SdkNode node, bool date) {
    return date ? jui_basic_field_short : sdk_number(node, jui_basic_field_variant);
}

static bool locked_text(SdkNode node, bool date, uint32_t fault) {
    bool set = !date && (sdk_number(node, jui_basic_field_read_only) != 0 || fault == sdk_loss_closed);
    return set || sdk_writes(node, value_slot(date)) == 0;
}

static uint32_t editor_flags(SdkNode node, int32_t kind, bool date, uint32_t fault) {
    uint32_t masked = kind == jui_basic_field_obscured ? sdk_editor_masked : 0;
    if (sdk_focused(node) == 0) {
        return masked;
    }
    uint32_t off = (sdk_disabled(node) != 0 ? sdk_editor_disabled : 0) | (locked_text(node, date, fault) ? sdk_editor_read_only : 0);
    if (date) {
        return off | basic_date_keyboard(node);
    }
    uint32_t number = kind == jui_basic_field_number ? sdk_editor_number | sdk_editor_decimal : 0;
    int32_t limit = sdk_number(node, jui_basic_field_max_length);
    uint32_t most = limit > 0 && limit < basic_field_limit_cap ? (uint32_t)limit : 0;
    return off | masked | number | most << sdk_editor_limit_shift;
}

static uint32_t value_style(int32_t kind) {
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

static uint32_t box_height(SdkNode node, uint32_t style, uint32_t width) {
    uint32_t control = sdk_token(sdk_token_control_height);
    if ((style & sdk_text_one_line) != 0) {
        return control;
    }
    SdkSize wrapped = sdk_text_size(node, jui_basic_field_value, style, inner_width(sdk_size(width, control)));
    uint32_t text = sdk_height(wrapped) + last_line(node) + text_inset() * basic_halves;
    return text > control ? text : control;
}

SdkSize basic_field_measure(SdkNode node, SdkSize max) {
    bool date = is_date(node);
    basic_mark_disabled(node, jui_basic_field_disabled);
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : basic_field_width;
    uint32_t style = value_style(kind_of_text(node, date));
    return sdk_size(width, sdk_label_space(node) + box_height(node, style, width) + message_height(node, date, width));
}

static SdkPoint text_origin(SdkPoint field) {
    return sdk_point(sdk_left(field) + sdk_token(sdk_token_control_padding), sdk_top(field) + text_inset());
}

static SdkPoint moved(SdkPoint origin, SdkPoint offset) {
    return sdk_point(sdk_left(origin) + sdk_left(offset), sdk_top(origin) + sdk_top(offset));
}

static void paint_selection(SdkPoint origin, SdkPoint first, SdkPoint last, uint32_t right) {
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t first_top = sdk_top(first);
    uint32_t last_top = sdk_top(last);
    for (uint32_t top = first_top; top <= last_top; top += line) {
        uint32_t left = top == first_top ? sdk_left(first) : 0;
        uint32_t end = top == last_top ? sdk_left(last) : right;
        uint32_t span = end > left ? end - left : 0;
        sdk_rect(moved(origin, sdk_point(left, top)), sdk_size(span, line), sdk_box_selection);
    }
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

static void describe(SdkNode node, bool date, uint32_t shown) {
    uint32_t failed = shown_check(node, date, shown);
    uint32_t fault = failed == 0 ? shown : basic_date_fine;
    sdk_scratch_clear();
    bool spoken = (date || fault != basic_date_fine) && note(node, date, fault);
    if (failed != 0) {
        spoken = append_slot(node, sdk_option(jui_basic_field_checks, failed - 1, sdk_option_message), spoken);
    }
    if (!date && sdk_text_length(node, jui_basic_field_value) == 0) {
        spoken = append_slot(node, jui_basic_field_placeholder, spoken);
    }
    if (spoken) {
        sdk_a11y_hint(node, 0, node, sdk_ref_scratch);
    }
}

static uint32_t shown_value_slot(SdkNode node, bool date, bool focused) {
    return date && !focused && basic_date_worded(node) ? sdk_ref_scratch : value_slot(date);
}

static void field_semantics(SdkNode node, bool date, int32_t kind, uint32_t fault) {
    sdk_a11y(node, date ? sdk_role_date_time : sdk_role_textbox, label_slot(date));
    uint32_t lines = kind == jui_basic_field_long ? sdk_a11y_multiline : 0;
    lines |= field_error(node, date, fault) != 0 ? sdk_a11y_invalid : 0;
    lines |= locked_text(node, date, fault) ? sdk_a11y_read_only : 0;
    lines |= kind == jui_basic_field_obscured ? sdk_a11y_protected : 0;
    uint32_t shown = kind == jui_basic_field_obscured ? sdk_slot_count : shown_value_slot(node, date, sdk_focused(node) != 0);
    sdk_a11y_state(node, lines, shown);
    describe(node, date, fault);
}

static void paint_value(SdkNode node, bool date, uint32_t style, SdkPoint origin) {
    bool focused = sdk_focused(node) != 0;
    bool empty = sdk_text_length(node, value_slot(date)) == 0;
    if (!empty || focused) {
        sdk_text_draw(node, shown_value_slot(node, date, focused), origin, style);
    }
    if (!empty) {
        return;
    }
    if (!date) {
        sdk_text_draw(node, jui_basic_field_placeholder, origin, sdk_style_placeholder | sdk_text_one_line);
    } else if (basic_date_note(node, basic_date_fine)) {
        sdk_text_draw(node, sdk_ref_scratch, origin, sdk_style_placeholder | sdk_text_one_line);
    }
}

static uint32_t box_variant(SdkNode node, bool date, bool focused, uint32_t fault) {
    bool hovered = sdk_hovered(node) != 0 && !locked_text(node, date, fault);
    uint32_t state = (focused ? sdk_variant_focused : 0) | (hovered ? sdk_variant_hover : 0);
    return sdk_box_field | (state | field_error(node, date, fault)) << sdk_variant_shift;
}

static uint32_t paint_box(SdkNode node, bool date, SdkPoint field, SdkSize box) {
    uint32_t fault = shown_fault(node, date);
    sdk_rect(field, box, box_variant(node, date, sdk_focused(node) != 0, fault) | sdk_rect_eases);
    uint32_t note_slot = message_slot(node, date, fault);
    if (note_slot != sdk_slot_count) {
        basic_note_draw(node, note_slot, sdk_point(sdk_left(field), sdk_top(field) + sdk_height(box)), sdk_width(box));
    }
    return fault;
}

static uint32_t paint_header(SdkNode node, bool date, SdkPoint point) {
    uint32_t above = sdk_label_space(node);
    basic_disable(node);
    if (above > 0) {
        sdk_text_draw(node, label_slot(date), point, sdk_style_caption | sdk_text_one_line);
    }
    return above;
}

void basic_field_paint(SdkNode node, SdkPoint point, SdkSize size) {
    bool date = is_date(node);
    int32_t kind = kind_of_text(node, date);
    uint32_t style = value_style(kind);
    SdkPoint field = sdk_point(sdk_left(point), sdk_top(point) + paint_header(node, date, point));
    SdkSize box = sdk_size(sdk_width(size), box_height(node, style, sdk_width(size)));
    uint32_t fault = paint_box(node, date, field, box);
    uint32_t flags = editor_flags(node, kind, date, fault);
    sdk_text_editor(node, value_slot(date), flags);
    SdkPoint origin = text_origin(field);
    paint_value(node, date, style, origin);
    if (sdk_focused(node) != 0 && sdk_disabled(node) == 0) {
        SdkPoint caret = basic_editor_marked(node, value_slot(date), style, origin);
        if ((flags & sdk_editor_read_only) == 0) {
            basic_editor_caret(caret);
        }
    }
    sdk_focus(node, field, box);
    field_semantics(node, date, kind, fault);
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

static uint32_t typed(SdkNode node, bool date, uint32_t slot, uint32_t code_point) {
    if (sdk_text_edit(node, slot, sdk_edit_insert, code_point) == sdk_node_none) {
        return 0;
    }
    if (date) {
        basic_date_from_typed(node);
    }
    return 1;
}

__attribute__((minsize)) uint32_t basic_field_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool date = is_date(node);
    uint32_t slot = value_slot(date);
    if (kind == sdk_event_press) {
        bool words = date && sdk_text_edit(node, slot, sdk_edit_caret, 0) == 0 && basic_date_worded(node);
        uint32_t used = basic_editor_press(node, slot, value_style(kind_of_text(node, date)), argument);
        if (words) {
            (void)sdk_text_edit(node, slot, sdk_edit_caret_to, sdk_byte_end);
        }
        return used;
    }
    if (kind == sdk_event_text) {
        return typed(node, date, slot, argument);
    }
    return 0;
}
