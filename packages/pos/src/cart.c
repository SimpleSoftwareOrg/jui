#include "parts.h"

enum {
    part_minus = 1,
    part_plus = 2,
    minus_parts = 3,
    narrow_room = 96,
    hold_delay_ms = 600,
    hold_step_ms = 200,
    part_mask = 3,
    hold_repeated = 4
};

static const uint32_t half_clock = 2147483648u;

static uint32_t plus_start(SdkNode node) {
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t qty = sdk_width(sdk_text_size(node, pos_cart_line_quantity, sdk_style_strong, 0));
    return cell + (qty > cell ? qty + sdk_token(sdk_token_gap) : cell);
}

static uint32_t text_start(SdkNode node) {
    return plus_start(node) + sdk_token(sdk_token_control_height) + sdk_token(sdk_token_gap) * pos_halves;
}

static uint32_t remaining(uint32_t whole, uint32_t used) {
    return whole > used ? whole - used : 0;
}

static uint32_t text_room(SdkNode node, uint32_t width) {
    return remaining(width, text_start(node));
}

static uint32_t label_width(SdkNode node) {
    return sdk_width(sdk_text_size(node, pos_cart_line_label, sdk_style_body, 0));
}

static uint32_t price_width(SdkNode node) {
    return sdk_width(sdk_text_size(node, pos_cart_line_price, sdk_style_strong, 0));
}

static uint32_t note_height(SdkNode node) {
    return sdk_text_length(node, pos_cart_line_note) > 0 ? sdk_token(sdk_token_line_height_caption) : 0;
}

static bool stacked(SdkNode node, uint32_t width) {
    return label_width(node) + sdk_token(sdk_token_gap) + price_width(node) > text_room(node, width);
}

static bool below(SdkNode node, uint32_t width) {
    uint32_t room = text_room(node, width);
    return room < price_width(node) || (room < narrow_room && room < label_width(node));
}

static bool price_under(SdkNode node, uint32_t width) {
    uint32_t used = plus_start(node) + sdk_token(sdk_token_control_height) + sdk_token(sdk_token_gap);
    return price_width(node) > remaining(width, used);
}

static uint32_t stepper_top(SdkNode node, uint32_t width) {
    return below(node, width) ? sdk_token(sdk_token_line_height_body) + note_height(node) : 0;
}

static uint32_t line_height(SdkNode node, uint32_t width) {
    uint32_t body = sdk_token(sdk_token_line_height_body);
    uint32_t note = note_height(node);
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t head = body + note;
    uint32_t height;
    if (below(node, width)) {
        height = head + (price_under(node, width) ? cell + body : pos_more(cell, body));
    } else {
        uint32_t text = head + (stacked(node, width) ? body : 0);
        height = pos_more(cell, text);
    }
    return height + sdk_token(sdk_token_gap) * pos_halves;
}

SdkSize pos_line_measure(SdkNode node, SdkSize max) {
    uint32_t width = pos_fill(max, pos_line_width);
    return sdk_size(width, line_height(node, width));
}

static int32_t lowest(SdkNode node) {
    int32_t min = sdk_number(node, pos_cart_line_min);
    return min > 0 ? min : 0;
}

static uint32_t part_at(SdkNode node, SdkPoint where) {
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t width = sdk_width(sdk_child_size(node));
    if (below(node, width)) {
        uint32_t top = sdk_token(sdk_token_gap) + stepper_top(node, width);
        uint32_t row = sdk_top(where);
        if (row < top || (price_under(node, width) && row >= top + cell)) {
            return 0;
        }
    }
    uint32_t left = sdk_left(where);
    uint32_t plus = plus_start(node);
    return left < cell ? part_minus : (left >= plus && left - plus < cell ? part_plus : 0);
}

static bool part_off(SdkNode node, uint32_t part) {
    bool least = part == part_minus && sdk_number(node, pos_cart_line_quantity) <= lowest(node);
    return least || sdk_writes(node, pos_cart_line_quantity) == 0;
}

static uint32_t pressed_part(SdkNode node) {
    return sdk_pressed(node) != 0 ? sdk_pressed_part() : 0;
}

static uint32_t pointed_part(SdkNode node, uint32_t pressed) {
    SdkPoint where = sdk_hover_point(node);
    uint32_t part = where == sdk_hover_none ? 0 : part_at(node, where);
    if (part != 0) {
        sdk_hover_takes(node, part_off(node, part) ? 0 : 1);
    }
    return pressed != 0 && pressed != part ? 0 : part;
}

static void stepper(SdkNode node, SdkPoint point, uint32_t part) {
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t pressed = pressed_part(node);
    bool holding = pressed == part && (sdk_state(node) & hold_repeated) != 0;
    uint32_t states = pressed == part ? sdk_variant_pressed : 0;
    states = part_off(node, part) && !holding ? sdk_variant_disabled : states | (pointed_part(node, pressed) == part ? sdk_variant_hover : 0);
    SdkPoint corner = sdk_point(sdk_left(point) + (part == part_plus ? plus_start(node) : 0), sdk_top(point));
    sdk_rect(corner, sdk_size(cell, cell), sdk_box_button | states << sdk_variant_shift);
    SdkPoint middle = sdk_point(sdk_left(corner) + pos_centered(cell, icon), sdk_top(corner) + pos_centered(cell, icon));
    if (part == part_plus) {
        sdk_icon(middle, sdk_size(icon, icon), pos_icon_add, sdk_style_body);
        return;
    }
    uint32_t thick = pos_halves;
    sdk_rect(sdk_point(sdk_left(middle) + icon / minus_parts, sdk_top(middle) + pos_centered(icon, thick)), sdk_size(icon / minus_parts, thick), sdk_box_caret);
}

static void quantity(SdkNode node, SdkPoint point) {
    uint32_t cell = sdk_token(sdk_token_control_height);
    SdkSize text = sdk_text_size(node, pos_cart_line_quantity, sdk_style_strong, 0);
    uint32_t room = plus_start(node) - cell;
    SdkPoint spot = sdk_point(sdk_left(point) + cell + pos_centered(room, sdk_width(text)), sdk_top(point) + pos_centered(cell, sdk_height(text)));
    sdk_text_draw_width(node, pos_cart_line_quantity, spot, sdk_style_strong | sdk_text_one_line | sdk_text_uncut);
}

static void say_part(SdkNode node, uint32_t part, SdkPoint corner, const char *word) {
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t entry = sdk_a11y_row(node, part, 0, sdk_role_button);
    sdk_a11y_row_box(entry, sdk_point(sdk_left(corner) + (part == part_plus ? plus_start(node) : 0), sdk_top(corner)), sdk_size(cell, cell));
    sdk_scratch_clear();
    pos_put_text(word);
    pos_put_slot(node, pos_cart_line_label);
    sdk_a11y_row_text(entry, sdk_ref_scratch);
    sdk_a11y_row_state(entry, part_off(node, part) ? sdk_a11y_disabled : 0);
}

static void say_line(SdkNode node, SdkPoint inner) {
    sdk_scratch_clear();
    pos_put_slot(node, pos_cart_line_label);
    pos_put_text(", ");
    pos_put_slot(node, pos_cart_line_quantity);
    pos_put_text(", ");
    pos_put_slot(node, pos_cart_line_price);
    sdk_a11y(node, sdk_role_listitem, sdk_ref_scratch);
    if (sdk_text_length(node, pos_cart_line_note) > 0) {
        sdk_a11y_description(node, pos_cart_line_note);
    }
    say_part(node, part_minus, inner, "Remove one ");
    say_part(node, part_plus, inner, "Add one ");
}

static void draw_line(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style_width) {
    sdk_text_draw_width(node, slot, point, style_width | sdk_text_one_line);
}

static void texts(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t width = sdk_width(size);
    uint32_t body = sdk_token(sdk_token_line_height_body);
    uint32_t note = note_height(node);
    uint32_t price_w = price_width(node);
    uint32_t right = sdk_left(point) + width - pos_less(width, price_w);
    uint32_t top = sdk_top(point);
    bool under = below(node, width);
    uint32_t left = sdk_left(point) + (under ? 0 : text_start(node));
    uint32_t room = under ? width : text_room(node, width);
    uint32_t label = under || stacked(node, width) ? room : remaining(room, price_w + sdk_token(sdk_token_gap));
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t drop = under ? (price_under(node, width) ? cell : pos_centered(cell, body)) : 0;
    uint32_t price_y = under || stacked(node, width) ? body + note + drop : 0;
    sdk_text_draw_width(node, pos_cart_line_price, sdk_point(right, top + price_y), sdk_style_strong | sdk_text_one_line | sdk_text_uncut);
    draw_line(node, pos_cart_line_label, sdk_point(left, top), sdk_style_body | label << sdk_text_width_shift);
    draw_line(node, pos_cart_line_note, sdk_point(left, top + body), sdk_style_caption | room << sdk_text_width_shift);
}

static int32_t step_delta(uint32_t part) {
    return part == part_plus ? 1 : -1;
}

static int32_t next_quantity(SdkNode node, int32_t now, int32_t delta) {
    if ((delta > 0 && now == INT32_MAX) || (delta < 0 && now <= lowest(node))) {
        return now;
    }
    int32_t next = now + delta;
    return next < lowest(node) ? now : next;
}

static uint32_t time_ahead(uint32_t target, uint32_t now_ms) {
    uint32_t diff = target - now_ms;
    return diff > 0 && diff < half_clock ? diff : 0;
}

static void wake_due(SdkNode node, uint32_t next_time, uint32_t now_ms) {
    uint32_t wait = time_ahead(next_time, now_ms);
    sdk_set_anchor(node, next_time == 0 ? 1 : next_time);
    sdk_wake_after(node, wait != 0 ? wait : hold_step_ms);
}

static void finish_hold(SdkNode node) {
    uint32_t state = sdk_state(node);
    if (sdk_anchor(node) != 0) {
        sdk_set_anchor(node, 0);
    }
    if ((state & hold_repeated) == 0) {
        return;
    }
    int32_t before = (int32_t)sdk_mark(node);
    int32_t now = sdk_number(node, pos_cart_line_quantity);
    sdk_set_state(node, 0);
    sdk_set_mark(node, 0);
    sdk_history_quiet(node);
    sdk_write_number(node, pos_cart_line_quantity, before);
    sdk_write_number(node, pos_cart_line_quantity, now);
    (void)sdk_action(node, pos_cart_line_action);
}

static void step_hold(SdkNode node, uint32_t part, uint32_t now_ms, uint32_t due) {
    int32_t now = sdk_number(node, pos_cart_line_quantity);
    int32_t next = next_quantity(node, now, step_delta(part));
    if (next == now) {
        return;
    }
    uint32_t state = sdk_state(node);
    if ((state & hold_repeated) == 0) {
        sdk_set_mark(node, (uint32_t)now);
        sdk_set_state(node, state | hold_repeated);
    }
    sdk_history_quiet(node);
    sdk_write_number(node, pos_cart_line_quantity, next);
    wake_due(node, due + hold_step_ms, now_ms);
}

static void update_hold(SdkNode node) {
    uint32_t part = pressed_part(node);
    bool active = (part == part_minus || part == part_plus) && sdk_writes(node, pos_cart_line_quantity) != 0;
    if (!active) {
        finish_hold(node);
        return;
    }
    uint32_t now_ms = sdk_now_ms() + 1;
    uint32_t due = sdk_anchor(node);
    if (due == 0) {
        wake_due(node, now_ms + hold_delay_ms, now_ms);
        return;
    }
    uint32_t left = time_ahead(due, now_ms);
    if (left != 0) {
        sdk_wake_after(node, left);
        return;
    }
    step_hold(node, part, now_ms, due);
}

void pos_line_paint(SdkNode node, SdkPoint point, SdkSize size) {
    update_hold(node);
    uint32_t gap = sdk_token(sdk_token_gap);
    SdkPoint inner = sdk_point(sdk_left(point), sdk_top(point) + gap);
    SdkPoint stepper_at = sdk_point(sdk_left(inner), sdk_top(inner) + stepper_top(node, sdk_width(size)));
    stepper(node, stepper_at, part_minus);
    quantity(node, stepper_at);
    stepper(node, stepper_at, part_plus);
    texts(node, inner, size);
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t bottom = sdk_top(point) + sdk_height(size) - pos_less(sdk_height(size), thin);
    sdk_rect(sdk_point(sdk_left(point), bottom), sdk_size(sdk_width(size), thin), sdk_box_divider);
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
    sdk_focus(node, point, size);
    say_line(node, stepper_at);
}

static uint32_t step(SdkNode node, int32_t delta) {
    int32_t now = sdk_number(node, pos_cart_line_quantity);
    int32_t next = next_quantity(node, now, delta);
    if (next == now || sdk_action(node, sdk_slot_count) == 0) {
        return 1;
    }
    sdk_write_number(node, pos_cart_line_quantity, next);
    (void)sdk_action(node, pos_cart_line_action);
    return 1;
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t state = sdk_state(node);
    if ((state & hold_repeated) != 0) {
        sdk_set_state(node, hold_repeated);
        return 1;
    }
    sdk_set_state(node, 0);
    sdk_set_anchor(node, 0);
    uint32_t part = state & part_mask;
    return inside != 0 && part != 0 ? step(node, step_delta(part)) : 1;
}

static uint32_t step_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_key && (argument == sdk_key_up || argument == sdk_key_down)) {
        return step(node, argument == sdk_key_up ? 1 : -1);
    }
    if (kind == sdk_event_text && (argument == '+' || argument == '-')) {
        return step(node, argument == '+' ? 1 : -1);
    }
    return 0;
}

uint32_t pos_line_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_part) {
        return part_at(node, argument);
    }
    if (kind == sdk_event_press) {
        uint32_t part = part_at(node, argument);
        sdk_set_state(node, (sdk_state(node) & hold_repeated) | part);
        return part != 0 ? 1 : 0;
    }
    if (kind == sdk_event_release) {
        return released(node, argument);
    }
    return step_event(node, kind, argument);
}
