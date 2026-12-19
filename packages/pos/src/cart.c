#include "parts.h"

enum {
    part_minus = 1,
    part_plus = 2,
    stepper_cells = 3,
    minus_parts = 3
};

static uint32_t line_height(SdkNode node) {
    uint32_t text = sdk_token(sdk_token_line_height_body);
    text += sdk_text_length(node, pos_cart_line_note) > 0 ? sdk_token(sdk_token_line_height_caption) : 0;
    return pos_more(sdk_token(sdk_token_control_height), text) + sdk_token(sdk_token_gap) * pos_halves;
}

SdkSize pos_line_measure(SdkNode node, SdkSize max) {
    return sdk_size(pos_fill(max, pos_line_width), line_height(node));
}

static int32_t lowest(SdkNode node) {
    int32_t min = sdk_number(node, pos_cart_line_min);
    return min > 0 ? min : 0;
}

static void stepper(SdkNode node, SdkPoint point, uint32_t part) {
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    bool off = part == part_minus && sdk_number(node, pos_cart_line_quantity) <= lowest(node);
    uint32_t states = off ? sdk_variant_disabled : (sdk_state(node) == part ? sdk_variant_pressed : 0);
    SdkPoint corner = sdk_point(sdk_left(point) + (part == part_plus ? cell * pos_halves : 0), sdk_top(point));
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
    SdkSize text = sdk_text_size(node, pos_cart_line_quantity, sdk_style_strong, cell);
    SdkPoint spot = sdk_point(sdk_left(point) + cell + pos_centered(cell, sdk_width(text)), sdk_top(point) + pos_centered(cell, sdk_height(text)));
    sdk_text_draw(node, pos_cart_line_quantity, spot, sdk_style_strong);
}

static void texts(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t start = sdk_token(sdk_token_control_height) * stepper_cells + sdk_token(sdk_token_gap) * pos_halves;
    SdkSize price = sdk_text_size(node, pos_cart_line_price, sdk_style_strong, sdk_width(size));
    uint32_t right = sdk_left(point) + sdk_width(size) - pos_less(sdk_width(size), sdk_width(price));
    sdk_text_draw(node, pos_cart_line_price, sdk_point(right, sdk_top(point)), sdk_style_strong);
    sdk_text_draw(node, pos_cart_line_label, sdk_point(sdk_left(point) + start, sdk_top(point)), sdk_style_body);
    SdkPoint below = sdk_point(sdk_left(point) + start, sdk_top(point) + sdk_token(sdk_token_line_height_body));
    sdk_text_draw(node, pos_cart_line_note, below, sdk_style_caption);
}

void pos_line_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t gap = sdk_token(sdk_token_gap);
    SdkPoint inner = sdk_point(sdk_left(point), sdk_top(point) + gap);
    stepper(node, inner, part_minus);
    quantity(node, inner);
    stepper(node, inner, part_plus);
    texts(node, inner, size);
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t bottom = sdk_top(point) + sdk_height(size) - pos_less(sdk_height(size), thin);
    sdk_rect(sdk_point(sdk_left(point), bottom), sdk_size(sdk_width(size), thin), sdk_box_divider);
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_listitem, pos_cart_line_label);
}

static uint32_t step(SdkNode node, int32_t delta) {
    int32_t now = sdk_number(node, pos_cart_line_quantity);
    int32_t next = now + delta;
    if (next < lowest(node) || next == now) {
        return 1;
    }
    sdk_write_number(node, pos_cart_line_quantity, next);
    sdk_action(node, pos_cart_line_action);
    return 1;
}

static uint32_t part_at(SdkPoint where) {
    uint32_t cell = sdk_token(sdk_token_control_height);
    uint32_t column = sdk_left(where) / pos_more(cell, 1);
    return column == 0 ? part_minus : (column == pos_halves ? part_plus : 0);
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t part = sdk_state(node);
    sdk_set_state(node, 0);
    return inside != 0 && part != 0 ? step(node, part == part_plus ? 1 : -1) : 1;
}

uint32_t pos_line_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press) {
        sdk_set_state(node, part_at(argument));
        return sdk_state(node) != 0 ? 1 : 0;
    }
    if (kind == sdk_event_release) {
        return released(node, argument);
    }
    if (kind == sdk_event_key && (argument == sdk_key_up || argument == sdk_key_down)) {
        return step(node, argument == sdk_key_up ? 1 : -1);
    }
    return 0;
}
