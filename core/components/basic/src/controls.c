#include "core/frame/names.h"
#include "parts.h"

enum { icon_word_bytes = 16 };

static uint32_t text_style(SdkNode node) {
    return sdk_number(node, jui_basic_text_variant) == jui_basic_text_caption ? sdk_style_caption : sdk_style_body;
}

typedef struct {
    uint32_t role;
    uint32_t slot;
    uint32_t style;
    uint32_t above;
} TextLook;

static TextLook look_of(SdkNode node) {
    uint32_t style = text_style(node);
    uint32_t words = sdk_option(jui_basic_text_text, 0, sdk_option_heading);
    uint32_t level = sdk_heading(node, jui_basic_text_text);
    if (level == 0 || sdk_number(node, jui_basic_text_verbatim) != 0) {
        return (TextLook){sdk_role_text, level == 0 ? words : jui_basic_text_text, style, 0};
    }
    return (TextLook){sdk_role_heading, words, level == 1 ? sdk_style_title : sdk_style_heading, sdk_heading_space(node)};
}

SdkSize basic_text_measure(SdkNode node, SdkSize max) {
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : 0;
    TextLook look = look_of(node);
    SdkSize words = sdk_text_size(node, look.slot, look.style, width);
    return sdk_size(sdk_width(words), sdk_height(words) + look.above);
}

void basic_text_paint(SdkNode node, SdkPoint point, SdkSize size) {
    TextLook look = look_of(node);
    SdkPoint start = sdk_point(sdk_left(point), sdk_top(point) + look.above);
    sdk_text_draw_width(node, look.slot, start, look.style | sdk_width(size) << sdk_text_width_shift);
    sdk_a11y(node, look.role, look.slot);
}

uint32_t basic_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / basic_halves : 0;
}

uint32_t basic_states(SdkNode node) {
    uint32_t states = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    states |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    return states | (sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0);
}

void basic_mark_disabled(SdkNode node, uint32_t slot) {
    if (sdk_number(node, slot) != 0) {
        sdk_disable(node);
    }
}

void basic_disable(SdkNode node) {
    if (sdk_disabled(node) != 0) {
        sdk_ink(node, sdk_style_placeholder);
    }
}

uint32_t basic_number_loss(SdkNode node) {
    uint32_t loss = sdk_text_edit(node, jui_basic_field_value, sdk_edit_loss, 0);
    bool judged = loss == sdk_loss_none && sdk_number(node, jui_basic_field_variant) == jui_basic_field_number;
    uint32_t points = 0;
    uint32_t byte = judged ? 0 : sdk_byte_end;
    for (uint32_t i = 0; byte != sdk_byte_end; i++) {
        byte = sdk_text_byte(node, jui_basic_field_value, i);
        points += byte == '.' ? 1 : 0;
        points += byte == '-' && i > 0 ? basic_halves : 0;
    }
    return points > 1 ? sdk_loss_unread : loss;
}

uint32_t basic_failed(SdkNode node, uint32_t checks, uint32_t value) {
    return sdk_option_count(node, checks) == 0 || sdk_quiet(node, value) != 0 ? 0 : sdk_check_failed(node, checks);
}

uint32_t basic_error(SdkNode node, uint32_t checks, uint32_t value) {
    return basic_failed(node, checks, value) != 0 ? sdk_variant_error : 0;
}

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static bool button_busy(SdkNode node) {
    return sdk_number(node, jui_basic_button_busy) != 0 || sdk_awaiting(node) != 0;
}

static uint32_t button_sign(SdkNode node) {
    bool menu = sdk_opens(node) == sdk_opens_menu && sdk_kind(sdk_child(node, 0)) != jui_basic_icon;
    uint32_t arrow = menu ? basic_icon_down : 0;
    return button_busy(node) ? basic_icon_refresh : arrow;
}

static uint32_t sign_room(uint32_t sign) {
    return sign != 0 ? sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap) : 0;
}

static uint32_t taken_room(SdkNode node) {
    return sdk_token(sdk_token_control_padding) * basic_halves + sign_room(button_sign(node));
}

void basic_button_constrain(SdkNode node, SdkSize max) {
    uint32_t taken = taken_room(node);
    uint32_t width = sdk_width(max) > taken ? sdk_width(max) - taken : 0;
    if (sdk_child_count(node) > 0) {
        sdk_constrain(sdk_child(node, 0), sdk_size(width, sdk_height(max)));
    }
}

SdkSize basic_button_measure(SdkNode node, SdkSize max) {
    SdkSize child = sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
    uint32_t width = sdk_width(child) + taken_room(node);
    (void)max;
    uint32_t height = sdk_height(child);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t least = sdk_token(sdk_token_control_height);
    height += height > line && least > line ? least - line : 0;
    return sdk_size(width, larger(height, least));
}

static SdkSize fitted(SdkNode node, SdkSize label, SdkSize size) {
    uint32_t taken = taken_room(node);
    uint32_t room = sdk_width(size) > taken ? sdk_width(size) - taken : 0;
    uint32_t width = sdk_width(label) < room ? sdk_width(label) : room;
    uint32_t height = sdk_height(label) < sdk_height(size) ? sdk_height(label) : sdk_height(size);
    return sdk_size(width, height);
}

static bool button_held(SdkNode node) {
    return sdk_check_failed(node, jui_basic_button_checks) != 0;
}

static bool button_off(SdkNode node) {
    return button_held(node) || button_busy(node);
}

static uint32_t button_box(SdkNode node, bool off) {
    int32_t variant = sdk_number(node, jui_basic_button_variant);
    uint32_t box = variant == jui_basic_variant_primary ? sdk_box_button_primary : sdk_box_button;
    box = variant == jui_basic_variant_borderless ? sdk_box_button_borderless : box;
    uint32_t state = basic_states(node) | (sdk_state(node) != 0 ? sdk_variant_pressed : 0);
    return box | (off ? sdk_variant_disabled | (state & sdk_variant_focused) : state) << sdk_variant_shift;
}

static uint32_t button_ink(SdkNode node, bool off) {
    int32_t variant = sdk_number(node, jui_basic_button_variant);
    uint32_t plain = variant == jui_basic_variant_borderless ? sdk_style_borderless : sdk_style_body;
    uint32_t ink = variant == jui_basic_variant_primary ? sdk_style_inverse : plain;
    return off ? sdk_style_placeholder : ink;
}

static void button_access(SdkNode node, SdkPoint point, SdkSize size, bool off) {
    if (!button_busy(node)) {
        sdk_focus(node, point, size);
        if (off) {
            sdk_hover_takes(node, 1);
        }
    }
    sdk_a11y(node, sdk_role_button, sdk_slot_count);
    uint32_t busy = button_busy(node) ? sdk_a11y_busy : 0;
    uint32_t opens = sdk_opens(node) != sdk_opens_nothing ? sdk_a11y_has_expanded : 0;
    sdk_a11y_state(node, (off ? sdk_a11y_disabled : 0) | busy | opens, sdk_slot_count);
}

static void paint_sign(SdkPoint point, uint32_t height, uint32_t sign, uint32_t ink) {
    uint32_t side = sdk_token(sdk_token_icon_size);
    if (sign != 0) {
        sdk_icon(sdk_point(sdk_left(point), sdk_top(point) + basic_centered(height, side)), sdk_size(side, side), sign, ink);
    }
}

void basic_button_paint(SdkNode node, SdkPoint point, SdkSize size) {
    bool off = button_off(node);
    uint32_t sign = button_sign(node);
    uint32_t ink = button_ink(node, off);
    SdkSize label = sdk_child_count(node) > 0 ? fitted(node, sdk_child_size(sdk_child(node, 0)), size) : 0;
    uint32_t left = sdk_left(point) + basic_centered(sdk_width(size), sdk_width(label) + sign_room(sign));
    uint32_t before = sign == basic_icon_refresh ? sign_room(sign) : 0;
    sdk_rect(point, size, button_box(node, off) | sdk_rect_eases);
    if (ink != sdk_style_body) {
        sdk_ink(node, ink);
    }
    paint_sign(sdk_point(before > 0 ? left : left + sdk_width(label) + sdk_token(sdk_token_gap), sdk_top(point)), sdk_height(size), sign, ink);
    if (sdk_child_count(node) > 0) {
        uint32_t top = sdk_top(point) + basic_centered(sdk_height(size), sdk_height(label));
        sdk_place(sdk_child(node, 0), sdk_point(left + before, top), label);
    }
    button_access(node, point, size, off);
}

static bool opens_modal(SdkNode node) {
    SdkNode parent = sdk_parent(node);
    return parent != sdk_node_none && sdk_kind(parent) == jui_basic_modal && !basic_is_dialog(parent) && sdk_child(parent, 0) == node;
}

static uint32_t trial(SdkNode node) {
    if (button_held(node)) {
        return jui_try_held;
    }
    return sdk_number(node, jui_basic_button_variant) == jui_basic_variant_primary ? jui_try_sends : jui_try_plain;
}

static uint32_t activated(SdkNode node) {
    if (jui_frame_try(node, trial(node))) {
        return 1;
    }
    if (sdk_opens(node) != sdk_opens_nothing) {
        return 0;
    }
    if (sdk_action(node, jui_basic_button_action) != 0 && sdk_number(node, jui_basic_button_busy_on_press) != 0) {
        sdk_await(node, jui_basic_button_busy);
    }
    if (opens_modal(node)) {
        sdk_set_state(sdk_parent(node), 1);
    }
    return 1;
}

uint32_t basic_button_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (button_busy(node)) {
        sdk_set_state(node, 0);
        return 0;
    }
    bool activate = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    if (kind == sdk_event_press) {
        sdk_set_state(node, 1);
        return 1;
    }
    if (kind == sdk_event_release) {
        activate = sdk_state(node) != 0 && argument != 0;
        sdk_set_state(node, 0);
    }
    return activate ? activated(node) : 0;
}

static uint32_t check_room(uint32_t width) {
    uint32_t lead = sdk_token(sdk_token_check_size) + sdk_token(sdk_token_gap);
    return width > lead ? width - lead : 0;
}

SdkSize basic_check_measure(SdkNode node, SdkSize max) {
    basic_mark_disabled(node, jui_basic_check_disabled);
    uint32_t box = sdk_token(sdk_token_check_size);
    uint32_t gap = sdk_token(sdk_token_gap);
    SdkSize label = sdk_text_size(node, jui_basic_check_label, sdk_style_body, check_room(sdk_width(max)));
    uint32_t target = sdk_token(sdk_token_control_height);
    return sdk_size(larger(box + gap + sdk_width(label), target), larger(larger(sdk_height(label), box), target));
}

void basic_check_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t box = sdk_token(sdk_token_check_size);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t top = sdk_top(point) + basic_centered(sdk_height(size), box);
    uint32_t style = sdk_number(node, jui_basic_check_value) != 0 ? sdk_box_check_mark : sdk_box_check_off;
    basic_disable(node);
    style |= (basic_states(node) | basic_error(node, jui_basic_check_checks, jui_basic_check_value)) << sdk_variant_shift;
    sdk_rect(sdk_point(sdk_left(point), top), sdk_size(box, box), style | sdk_rect_eases);
    uint32_t inner = check_room(sdk_width(size));
    uint32_t line = sdk_height(sdk_text_size(node, jui_basic_check_label, sdk_style_body, inner));
    SdkPoint text = sdk_point(sdk_left(point) + box + gap, sdk_top(point) + basic_centered(sdk_height(size), line));
    sdk_text_draw_width(node, jui_basic_check_label, text, sdk_style_body | inner << sdk_text_width_shift);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_checkbox, jui_basic_check_label);
    uint32_t checked = sdk_number(node, jui_basic_check_value) != 0 ? sdk_a11y_checked : 0;
    uint32_t invalid = basic_error(node, jui_basic_check_checks, jui_basic_check_value) != 0 ? sdk_a11y_invalid : 0;
    sdk_a11y_state(node, sdk_a11y_has_checked | checked | invalid, sdk_slot_count);
}

uint32_t basic_check_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press) {
        return 1;
    }
    bool toggle = (kind == sdk_event_release && argument != 0) || (kind == sdk_event_key && argument == sdk_key_space);
    if (toggle) {
        sdk_write_flag(node, jui_basic_check_value, sdk_number(node, jui_basic_check_value) == 0 ? 1 : 0);
    }
    return toggle ? 1 : 0;
}

SdkSize basic_icon_measure(SdkNode node, SdkSize max) {
    uint32_t size = sdk_token(sdk_token_icon_size);
    (void)node;
    (void)max;
    return sdk_size(size, size);
}

static bool word_matches(const char *word, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (word[i] == '\0' || (uint8_t)word[i] != bytes[i]) {
            return false;
        }
    }
    return word[length] == '\0';
}

static int32_t icon_named(SdkNode node) {
    int32_t number = sdk_number(node, jui_basic_icon_name);
    if (number != 0) {
        return number;
    }
    uint8_t word[icon_word_bytes];
    SdkTextSpan span = {word, sizeof word, 0};
    uint32_t length = sdk_text_copy(node, jui_basic_icon_name, &span);
    const char *entry = jui_basic_names_text;
    for (uint32_t i = 0; length > 0 && length <= sizeof word && i < jui_basic_icon_name_count; i++) {
        if (word_matches(entry, word, length)) {
            return (int32_t)i + 1;
        }
        while (*entry != '\0') {
            entry++;
        }
        entry++;
    }
    return 0;
}

void basic_icon_paint(SdkNode node, SdkPoint point, SdkSize size) {
    int32_t name = icon_named(node);
    uint32_t icon = name > 0 ? (uint32_t)name - 1 : basic_icon_unknown;
    sdk_icon(point, size, icon, sdk_style_body);
}
