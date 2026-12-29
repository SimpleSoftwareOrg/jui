#include "parts.h"

enum {
    key_scale = 3,
    default_max = 999999,
    code_zero = 48,
    code_nine = 57,
    pad_width = 240,
    key_rows_total = 5,
    hold_wait_ms = 500,
    hold_step_ms = 150
};

static uint32_t key_height(void) {
    return sdk_token(sdk_token_control_height) * key_scale / pos_halves;
}

static uint32_t limit(SdkNode node) {
    int32_t max = sdk_number(node, pos_keypad_max);
    return max > 0 ? (uint32_t)max : default_max;
}

static uint32_t base_amount(int32_t raw) {
    return raw > 0 ? (uint32_t)raw : 0;
}

static uint32_t readout_height(void) {
    return sdk_token(sdk_token_control_height) + sdk_token(sdk_token_gap);
}

SdkSize pos_keypad_measure(SdkNode node, SdkSize max) {
    uint32_t gap = sdk_token(sdk_token_gap);
    (void)node;
    return sdk_size(pos_fill(max, pad_width), readout_height() + key_rows_total * key_height() + (key_rows_total - 1) * gap);
}

static void readout(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t height = sdk_token(sdk_token_control_height);
    sdk_rect(point, sdk_size(width, height), sdk_box_field);
    uint32_t value = pos_readout(node);
    SdkSize digits = sdk_text_size(node, value, sdk_style_strong, sdk_pack_mask);
    uint32_t right = sdk_left(point) + width - padding;
    uint32_t left = right > sdk_width(digits) ? right - sdk_width(digits) : sdk_left(point);
    SdkPoint first = sdk_point(left, sdk_top(point) + pos_centered(height, sdk_height(digits)));
    sdk_text_draw_width(node, value, first, sdk_style_strong | sdk_text_one_line | sdk_text_uncut);
    SdkPoint start = sdk_point(sdk_left(point) + padding, sdk_top(point) + pos_centered(height, sdk_token(sdk_token_line_height_caption)));
    uint32_t room = left > sdk_left(start) ? left - sdk_left(start) : 0;
    sdk_text_draw_width(node, pos_keypad_label, start, sdk_style_caption | sdk_text_one_line | room << sdk_text_width_shift);
}

static SdkPoint key_corner(SdkPoint point, uint32_t cell, uint32_t key) {
    uint32_t pitch = cell + sdk_token(sdk_token_gap);
    uint32_t row_pitch = key_height() + sdk_token(sdk_token_gap);
    return sdk_point(sdk_left(point) + key % pos_keypad_columns * pitch, sdk_top(point) + key / pos_keypad_columns * row_pitch);
}

static uint32_t key_at(SdkSize size, SdkPoint where) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t cell = pos_grid_cell(sdk_width(size), pos_keypad_columns, gap);
    if (sdk_top(where) < readout_height()) {
        return pos_key_none;
    }
    uint32_t row = (sdk_top(where) - readout_height()) / (key_height() + gap);
    if (row >= pos_keypad_rows) {
        return row == pos_keypad_rows ? pos_key_ok : pos_key_none;
    }
    return row * pos_keypad_columns + pos_less(sdk_left(where) / (cell + gap), pos_keypad_columns - 1);
}

static void key_face(SdkNode node, uint32_t key, SdkPoint corner, uint32_t cell) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint middle = sdk_point(sdk_left(corner) + pos_centered(cell, icon), sdk_top(corner) + pos_centered(key_height(), icon));
    if (key == pos_key_delete) {
        sdk_icon(middle, sdk_size(icon, icon), pos_icon_back, sdk_style_body);
        return;
    }
    uint32_t text = sdk_option(pos_keypad_keys, key, sdk_option_label);
    SdkSize measured = sdk_text_size(node, text, sdk_style_strong, 0);
    uint32_t left = sdk_left(corner) + pos_centered(cell, sdk_width(measured));
    SdkPoint start = sdk_point(left, sdk_top(corner) + pos_centered(key_height(), sdk_height(measured)));
    sdk_text_draw_width(node, text, start, sdk_style_strong | sdk_text_one_line | sdk_text_uncut);
}

static uint32_t pressed_part(SdkNode node) {
    return sdk_pressed(node) != 0 ? sdk_pressed_part() : 0;
}

static void ok_key(SdkPoint corner, uint32_t width, uint32_t pointed, uint32_t pressed) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t states = pressed == pos_key_ok + 1 ? sdk_variant_pressed : 0;
    states |= pointed == pos_key_ok ? sdk_variant_hover : 0;
    sdk_rect(corner, sdk_size(width, key_height()), sdk_box_button_primary | states << sdk_variant_shift);
    SdkPoint middle = sdk_point(sdk_left(corner) + pos_centered(width, icon), sdk_top(corner) + pos_centered(key_height(), icon));
    sdk_icon(middle, sdk_size(icon, icon), pos_icon_check, sdk_style_inverse);
}

static uint32_t pointed_key(SdkNode node, uint32_t pressed) {
    SdkPoint where = sdk_hover_point(node);
    uint32_t key = where == sdk_hover_none ? pos_key_none : key_at(sdk_child_size(node), where);
    if (key != pos_key_none) {
        sdk_hover_takes(node, 1);
    }
    return pressed != 0 && pressed != key + 1 ? pos_key_none : key;
}

static void paint_keys(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t pressed = pressed_part(node);
    uint32_t pointed = pointed_key(node, pressed);
    uint32_t cell = pos_grid_cell(sdk_width(size), pos_keypad_columns, sdk_token(sdk_token_gap));
    for (uint32_t key = 0; key < pos_keypad_keys_total; key++) {
        SdkPoint corner = key_corner(point, cell, key);
        uint32_t states = (pressed == key + 1 ? sdk_variant_pressed : 0) | (pointed == key ? sdk_variant_hover : 0);
        sdk_rect(corner, sdk_size(cell, key_height()), sdk_box_button | states << sdk_variant_shift);
        key_face(node, key, corner, cell);
    }
    ok_key(key_corner(point, cell, pos_key_ok), sdk_width(size), pointed, pressed);
}

static bool finish_hold(SdkNode node) {
    uint32_t mark = sdk_mark(node);
    if (mark != 0) {
        uint32_t current = (uint32_t)sdk_number(node, pos_keypad_value);
        sdk_history_quiet(node);
        sdk_write_number(node, pos_keypad_value, (int32_t)(mark - 1));
        sdk_write_number(node, pos_keypad_value, (int32_t)current);
        sdk_set_mark(node, 0);
    }
    sdk_set_anchor(node, 0);
    return mark != 0;
}

static void step_delete(SdkNode node, uint32_t value, uint32_t now) {
    uint32_t next = pos_keypad_apply(value, pos_key_delete, limit(node));
    sdk_history_quiet(node);
    sdk_write_number(node, pos_keypad_value, (int32_t)next);
    uint32_t after = (uint32_t)sdk_number(node, pos_keypad_value);
    if (after != value) {
        if (sdk_mark(node) == 0) {
            sdk_set_mark(node, value + 1);
        }
        sdk_set_anchor(node, now);
    }
    if (next != 0 && after == next) {
        sdk_wake_after(node, hold_step_ms);
    }
}

static void tick_delete(SdkNode node, uint32_t value, uint32_t now) {
    uint32_t anchor = sdk_anchor(node);
    if (anchor == 0) {
        sdk_set_anchor(node, now);
        anchor = now;
    }
    uint32_t wait = sdk_mark(node) != 0 ? hold_step_ms : hold_wait_ms;
    uint32_t elapsed = now - anchor;
    if (elapsed >= wait) {
        step_delete(node, value, now);
    } else {
        sdk_wake_after(node, wait - elapsed);
    }
}

static void hold_delete(SdkNode node) {
    if (pressed_part(node) != pos_key_delete + 1) {
        if (sdk_anchor(node) != 0) {
            (void)finish_hold(node);
        }
        return;
    }
    uint32_t value = base_amount(sdk_number(node, pos_keypad_value));
    if (value != 0 && sdk_writes(node, pos_keypad_value) != 0) {
        tick_delete(node, value, sdk_now_ms() + 1);
    }
}

void pos_keypad_paint(SdkNode node, SdkPoint point, SdkSize size) {
    hold_delete(node);
    readout(node, point, sdk_width(size));
    paint_keys(node, sdk_point(sdk_left(point), sdk_top(point) + readout_height()), size);
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
    sdk_focus(node, point, size);
    if (sdk_focused(node) != 0) {
        sdk_key_editor(node, sdk_editor_number | sdk_editor_own_keys);
    }
    sdk_a11y(node, sdk_role_group, pos_keypad_label);
    sdk_a11y_state(node, 0, pos_readout(node));
}

static void store(SdkNode node, int32_t raw, uint32_t next) {
    if ((int32_t)next != raw || sdk_text_length(node, pos_keypad_value) == 0) {
        sdk_write_number(node, pos_keypad_value, (int32_t)next);
    }
}

static uint32_t press_key(SdkNode node, uint32_t key) {
    if (key == pos_key_ok) {
        (void)sdk_action(node, pos_keypad_action);
        return 1;
    }
    int32_t raw = sdk_number(node, pos_keypad_value);
    store(node, raw, pos_keypad_apply(base_amount(raw), key, limit(node)));
    return 1;
}

static uint32_t typed(SdkNode node, uint32_t code) {
    if (code < code_zero || code > code_nine) {
        return 0;
    }
    int32_t raw = sdk_number(node, pos_keypad_value);
    store(node, raw, pos_keypad_digit(base_amount(raw), code - code_zero, limit(node)));
    return 1;
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t key = sdk_state(node) - 1;
    sdk_set_state(node, 0);
    if (finish_hold(node)) {
        return 1;
    }
    return inside != 0 && key < pos_key_none ? press_key(node, key) : 1;
}

uint32_t pos_keypad_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_part) {
        return key_at(sdk_child_size(node), argument) + 1;
    }
    if (kind == sdk_event_press) {
        sdk_set_state(node, key_at(sdk_child_size(node), argument) + 1);
        return 1;
    }
    if (kind == sdk_event_release) {
        return released(node, argument);
    }
    if (kind == sdk_event_key && (argument == sdk_key_backspace || argument == sdk_key_enter)) {
        return press_key(node, argument == sdk_key_enter ? pos_key_ok : pos_key_delete);
    }
    return kind == sdk_event_text ? typed(node, argument) : 0;
}
