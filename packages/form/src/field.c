#include "parts.h"

enum {
    code_bytes = 3,
    locale_bytes = 16,
    shown_bytes = 40,
    minus_sign = 0x2212,
    nbsp_sign = 0x00A0,
    nnbsp_sign = 0x202F,
    read_bytes = 64,
    decimal_base = 10,
    state_editing = 1,
    state_shift = 31,
    erased_bit = 1,
    draft_points = form_money_bytes - 1,
    lead_mask = 0xC0,
    lead_rest = 0x80,
    off_above = 0,
    len_above = 8,
    off_below = 8,
    len_below = 9,
    off_unread = 17,
    len_unread = 13,
    off_changed = 30,
    len_changed = 17,
    money_words_len = 47
};

typedef enum {
    fault_none,
    fault_above,
    fault_below,
    fault_unread,
    fault_changed
} MoneyFault;

typedef struct {
    uint8_t bytes[shown_bytes];
    uint32_t length;
} MoneyShown;

static const int64_t amount_most = 9007199254740991;
static const uint8_t money_words[money_words_len] = "At most At least Not an amountChanged elsewhere";
static const uint8_t text_unheld[] = {0xE2, 0x80, 0x93};

static FormMoneyStyle money_style(SdkNode node) {
    uint8_t tag[locale_bytes];
    uint32_t length = form_read_text(node, form_money_input_locale, tag, locale_bytes);
    FormMoneyStyle style = form_money_locale(tag, length);
    (void)form_read_text(node, form_money_input_currency, style.code, code_bytes);
    style.digits = form_currency_digits(style.code);
    return style;
}

static MoneyShown with_currency(SdkNode node, int64_t value) {
    MoneyShown shown;
    shown.length = form_money_text(value, money_style(node), shown.bytes, shown_bytes);
    return shown;
}

static int64_t floor_of(SdkNode node) {
    return sdk_number_wide(node, form_money_input_min);
}

static int64_t ceiling_of(SdkNode node) {
    bool given = sdk_text_length(node, form_money_input_max) > 0;
    return given ? sdk_number_wide(node, form_money_input_max) : amount_most;
}

static bool editing(SdkNode node) {
    return (sdk_state(node) & state_editing) != 0;
}

static uint32_t stands_for(int64_t value) {
    uint64_t bits = (uint64_t)value;
    uint32_t mixed = (bits ^ bits >> state_shift) & UINT32_MAX;
    return mixed << state_editing | state_editing;
}

static bool draft_of(SdkNode node, int64_t value) {
    FormMoneyStyle style = money_style(node);
    uint8_t text[form_money_bytes];
    style.group = 0;
    uint32_t length = value == 0 ? 0 : form_money_format(value, style, text, form_money_bytes);
    form_write_text(node, sdk_ref_local, text, length);
    bool kept = sdk_text_length(node, sdk_ref_local) == length;
    sdk_set_state(node, kept ? stands_for(value) : 0);
    sdk_set_anchor(node, kept ? length << erased_bit : 0);
    return kept;
}

static void draft_drop(SdkNode node) {
    form_write_text(node, sdk_ref_local, 0, 0);
    sdk_set_state(node, 0);
    sdk_set_anchor(node, 0);
}

static bool draft_read(SdkNode node, int64_t *minor) {
    uint8_t text[read_bytes];
    SdkTextSpan span = {text, read_bytes, 0};
    uint32_t length = sdk_text_copy(node, sdk_ref_local, &span);
    *minor = 0;
    if (length == 0 || length > read_bytes) {
        return length == 0;
    }
    FormMoneyStyle style = money_style(node);
    return !form_money_other_currency(text, length, style.code) && form_money_parse(text, length, style, minor);
}

static bool drafted(SdkNode node) {
    return editing(node) || draft_of(node, sdk_number_wide(node, form_money_input_value));
}

static bool draft_writes(SdkNode node, int64_t *amount) {
    int64_t minor = 0;
    if (!draft_read(node, &minor) || minor < -amount_most || minor > amount_most) {
        return false;
    }
    *amount = minor;
    return true;
}

static MoneyFault fault_of(SdkNode node) {
    int64_t minor = sdk_number_wide(node, form_money_input_value);
    if (sdk_holds(node) == 0) {
        return editing(node) ? fault_changed : fault_none;
    }
    if (editing(node) && !draft_read(node, &minor)) {
        return fault_unread;
    }
    if (sdk_quiet(node, form_money_input_value) != 0) {
        return fault_none;
    }
    if (minor > ceiling_of(node)) {
        return fault_above;
    }
    return minor < floor_of(node) ? fault_below : fault_none;
}

static void put_amount(SdkNode node, int64_t value) {
    MoneyShown shown = with_currency(node, value);
    form_put_bytes(shown.bytes, shown.length);
}

static void scratch_amount(SdkNode node, int64_t value) {
    sdk_scratch_clear();
    put_amount(node, value);
}

static void scratch_value(SdkNode node) {
    if (sdk_holds(node) != 0) {
        scratch_amount(node, sdk_number_wide(node, form_money_input_value));
        return;
    }
    sdk_scratch_clear();
    form_put_bytes(text_unheld, sizeof text_unheld);
}

static void note(SdkNode node, MoneyFault fault) {
    sdk_scratch_clear();
    if (fault == fault_unread || fault == fault_changed) {
        bool unread = fault == fault_unread;
        form_put_bytes(money_words + (unread ? off_unread : off_changed), unread ? len_unread : len_changed);
        return;
    }
    bool above = fault == fault_above;
    form_put_bytes(money_words + (above ? off_above : off_below), above ? len_above : len_below);
    put_amount(node, above ? ceiling_of(node) : floor_of(node));
}

static void caret_at(SdkNode node, uint32_t place) {
    uint32_t caret = sdk_text_edit(node, sdk_ref_local, sdk_edit_caret_to, place);
    (void)caret;
}

typedef struct {
    uint8_t bytes[form_money_bytes];
    uint32_t length;
} MoneyDraft;

static uint32_t trimmed(const uint8_t *text, uint32_t length, FormMoneyStyle style) {
    uint32_t whole = form_money_decimal(text, length, style);
    while (length > whole + 1 && text[length - 1] == '0') {
        length--;
    }
    return length == whole + 1 ? whole : length;
}

static bool same_sign(uint8_t first, uint8_t second) {
    return first == second || ((first == ',' || first == '.') && (second == ',' || second == '.'));
}

static uint32_t tail_match(const MoneyDraft *before, const MoneyDraft *after) {
    uint32_t match = 0;
    while (match < before->length && match < after->length &&
           same_sign(before->bytes[before->length - 1 - match], after->bytes[after->length - 1 - match])) {
        match++;
    }
    return match;
}

static uint32_t read_draft(SdkNode node, MoneyDraft *draft, FormMoneyStyle style) {
    uint32_t length = form_read_text(node, sdk_ref_local, draft->bytes, form_money_bytes);
    draft->length = trimmed(draft->bytes, length, style);
    return length;
}

static void redraft(SdkNode node, int64_t value) {
    if (!editing(node)) {
        (void)draft_of(node, value);
        return;
    }
    FormMoneyStyle style = money_style(node);
    uint32_t caret = sdk_text_edit(node, sdk_ref_local, sdk_edit_caret, 0);
    MoneyDraft before;
    uint32_t len_before = read_draft(node, &before, style);
    if (!draft_of(node, value)) {
        return;
    }
    MoneyDraft after;
    uint32_t len_after = read_draft(node, &after, style);
    bool replaced = len_before > 0 && len_after > 0 && caret == len_before && before.bytes[0] != after.bytes[0];
    uint32_t match = tail_match(&before, &after);
    uint32_t back = before.length > caret ? before.length - caret : 0;
    caret_at(node, replaced ? len_after : after.length - (back < match ? back : match));
}

void form_money_constrain(SdkNode node, SdkSize max) {
    int64_t value = sdk_number_wide(node, form_money_input_value);
    bool focused = max != 0 && sdk_focused(node) != 0;
    bool kept_back = editing(node) && sdk_holds(node) == 0;
    if (focused && !kept_back && sdk_state(node) != stands_for(value)) {
        redraft(node, value);
    } else if (max != 0 && !focused && editing(node)) {
        draft_drop(node);
    }
}

SdkSize form_money_measure(SdkNode node, SdkSize max) {
    SdkSize field = form_field_measure(node, form_money_input_label, max);
    MoneyFault fault = fault_of(node);
    uint32_t below = 0;
    if (fault != fault_none) {
        note(node, fault);
        below = form_text_lines(node, sdk_ref_scratch, sdk_style_note, sdk_width(field));
    }
    return sdk_size(sdk_width(field), sdk_height(field) + below);
}

static void paint_nothing(SdkNode node, SdkPoint inside) {
    uint32_t slot = form_money_input_placeholder;
    if (sdk_text_length(node, slot) == 0) {
        scratch_amount(node, 0);
        slot = sdk_ref_scratch;
    }
    sdk_text_draw(node, slot, inside, sdk_style_placeholder | sdk_text_one_line);
}

static void paint_draft(SdkNode node, SdkPoint inside) {
    sdk_text_draw(node, sdk_ref_local, inside, sdk_style_body | sdk_text_one_line);
    if (sdk_text_length(node, sdk_ref_local) == 0) {
        paint_nothing(node, inside);
    }
    if (sdk_focused(node) != 0) {
        form_editor_caret(node, sdk_ref_local, inside, form_money_input_value);
    }
}

static void paint_amount(SdkNode node, SdkPoint inside) {
    bool nothing = sdk_holds(node) != 0 && sdk_number_wide(node, form_money_input_value) == 0;
    if (nothing && sdk_text_length(node, form_money_input_placeholder) > 0) {
        paint_nothing(node, inside);
        return;
    }
    scratch_value(node);
    sdk_text_draw(node, sdk_ref_scratch, inside, sdk_style_body | sdk_text_one_line);
}

static void paint_fault(SdkNode node, SdkPoint point, uint32_t width, MoneyFault fault) {
    if (fault != fault_none) {
        uint32_t below = form_field_height(node, form_money_input_label);
        note(node, fault);
        sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(sdk_left(point), sdk_top(point) + below), sdk_style_note | width << sdk_text_width_shift);
        sdk_a11y_hint(node, 0, node, sdk_ref_scratch);
    }
}

static void describe(SdkNode node, uint32_t flags) {
    scratch_value(node);
    sdk_a11y(node, sdk_role_textbox, form_money_input_label);
    sdk_a11y_state(node, flags, editing(node) ? sdk_ref_local : sdk_ref_scratch);
}

void form_money_paint(SdkNode node, SdkPoint point, SdkSize size) {
    MoneyFault fault = fault_of(node);
    bool wrong = fault != fault_none;
    SdkPoint inside = form_field_box_marked(node, form_money_input_label, (FormBox){point, size}, wrong ? sdk_variant_error : 0);
    sdk_text_editor(node, sdk_ref_local, sdk_editor_number);
    if (editing(node)) {
        paint_draft(node, inside);
    } else {
        paint_amount(node, inside);
    }
    describe(node, wrong ? sdk_a11y_invalid : 0);
    paint_fault(node, point, sdk_width(size), fault);
}

static bool stays(uint8_t byte, FormMoneyStyle style) {
    return (byte >= '0' && byte <= '9') || byte == '-' || byte == style.decimal;
}

static uint32_t hit_amount(SdkNode node, SdkPoint where) {
    FormMoneyStyle style = money_style(node);
    MoneyShown shown = with_currency(node, sdk_number_wide(node, form_money_input_value));
    form_scratch_of(shown.bytes, shown.length);
    uint32_t hit = form_editor_hit(node, sdk_ref_scratch, where);
    uint32_t points = 0;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < shown.length && points <= hit; i++) {
        points += (shown.bytes[i] & lead_mask) != lead_rest ? 1 : 0;
        kept += points <= hit && stays(shown.bytes[i], style) ? 1 : 0;
    }
    return kept;
}

static uint32_t pressed(SdkNode node, SdkPoint where) {
    uint32_t place = editing(node) ? form_editor_hit(node, sdk_ref_local, where) : hit_amount(node, where);
    if (drafted(node)) {
        caret_at(node, place);
    }
    return 1;
}

static uint32_t typed(SdkNode node, uint32_t code_point) {
    uint32_t sign = code_point == minus_sign ? '-' : code_point == nbsp_sign || code_point == nnbsp_sign ? ' ' : code_point;
    return drafted(node) && sdk_text_edit(node, sdk_ref_local, sdk_edit_insert, sign) != sdk_node_none ? 1 : 0;
}

static uint32_t changed(SdkNode node) {
    int64_t amount = 0;
    if (!editing(node)) {
        return 1;
    }
    uint32_t length = sdk_text_length(node, sdk_ref_local);
    uint32_t before = sdk_anchor(node) >> erased_bit;
    if (!draft_writes(node, &amount)) {
        sdk_set_anchor(node, 0);
        return 1;
    }
    bool same = amount == sdk_number_wide(node, form_money_input_value) && sdk_text_length(node, form_money_input_value) != 0;
    if (!same) {
        sdk_write_wide(node, form_money_input_value, amount);
        sdk_set_state(node, stands_for(sdk_number_wide(node, form_money_input_value)));
    }
    sdk_set_anchor(node, length << erased_bit | (same && length < before ? erased_bit : 0));
    return 1;
}

static int64_t major_unit(SdkNode node) {
    int64_t unit = 1;
    for (uint32_t i = money_style(node).digits; i > 0; i--) {
        unit *= decimal_base;
    }
    return unit;
}

static int64_t within(SdkNode node, int64_t amount) {
    int64_t low = floor_of(node);
    int64_t high = ceiling_of(node);
    if (amount < low) {
        return low;
    }
    return amount > high ? high : amount;
}

static void redraft_end(SdkNode node) {
    if (draft_of(node, sdk_number_wide(node, form_money_input_value))) {
        caret_at(node, draft_points);
    }
}

static uint32_t stepped(SdkNode node, uint32_t key) {
    int64_t value = sdk_number_wide(node, form_money_input_value);
    int64_t unit = major_unit(node);
    sdk_write_wide(node, form_money_input_value, within(node, key == sdk_key_up ? value + unit : value - unit));
    redraft_end(node);
    return 1;
}

static uint32_t undo_refused(SdkNode node) {
    int64_t amount = 0;
    if (!editing(node) || sdk_writes(node, form_money_input_value) == 0) {
        return 0;
    }
    if (draft_writes(node, &amount)) {
        if ((sdk_anchor(node) & erased_bit) == 0) {
            return 0;
        }
        uint32_t before = sdk_text_length(node, sdk_ref_local);
        redraft_end(node);
        return sdk_text_length(node, sdk_ref_local) > before ? 1 : 0;
    }
    redraft_end(node);
    return 1;
}

uint32_t form_money_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_change: return changed(node);
    case sdk_event_text: return typed(node, argument);
    case sdk_event_press: return pressed(node, argument);
    case sdk_event_key:
        if (argument == sdk_key_undo) {
            return undo_refused(node);
        }
        return argument == sdk_key_up || argument == sdk_key_down ? stepped(node, argument) : 0;
    default: return 0;
    }
}
