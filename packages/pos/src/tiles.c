#include "parts.h"
#include "packages/shared/shared.h"

enum {
    default_columns = 3,
    tile_ems = 4,
    word_byte_limit = 255
};

static uint32_t grid_columns(SdkNode node, uint32_t width) {
    int32_t asked = sdk_number(node, pos_product_grid_columns);
    uint32_t columns = asked > 0 ? (uint32_t)asked : default_columns;
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t least = sdk_token(sdk_token_font_size_body) * tile_ems + gap;
    return pos_less(columns, pos_more((width + gap) / pos_more(least, 1), 1));
}

static uint32_t tile_height(void) {
    uint32_t inner = sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap) + sdk_token(sdk_token_line_height_body);
    return inner + sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_card_padding) * pos_halves;
}

SdkSize pos_tile_measure(SdkNode node, SdkSize max) {
    (void)node;
    return sdk_size(pos_fill(max, pos_tile_width), tile_height());
}

static bool disabled(SdkNode node) {
    return sdk_number(node, pos_product_tile_disabled) != 0;
}

static uint32_t inner_width(uint32_t width) {
    uint32_t inset = sdk_token(sdk_token_gap) * pos_halves;
    return width > inset ? width - inset : 0;
}

static uint32_t badge_bottom(SdkNode node, uint32_t width) {
    if (sdk_text_length(node, pos_product_tile_badge) == 0) {
        return 0;
    }
    uint32_t inset = sdk_token(sdk_token_gap) / pos_halves;
    return inset + sdk_height(sdk_text_size(node, pos_product_tile_badge, sdk_style_inverse, width));
}

static bool put_word_byte(uint32_t byte, uint32_t *held) {
    (*held)++;
    return *held <= word_byte_limit && sdk_scratch_put(byte) != 0;
}

static bool word_fits(SdkNode node, uint32_t style, uint32_t inner) {
    bool fits = sdk_width(sdk_text_size(node, sdk_ref_scratch, style, 0)) <= inner;
    sdk_scratch_clear();
    return fits;
}

static bool words_fit(SdkNode node, uint32_t style, uint32_t inner) {
    uint32_t held = 0;
    sdk_scratch_clear();
    for (uint32_t i = 0; ; i++) {
        uint32_t byte = sdk_text_byte(node, pos_product_tile_label, i);
        if (byte == ' ' || byte == sdk_byte_end) {
            if (!word_fits(node, style, inner)) { return false; }
            if (byte == sdk_byte_end) { return true; }
            held = 0;
        } else if (!put_word_byte(byte, &held)) {
            return false;
        }
    }
}

static uint32_t centered_text(SdkNode node, uint32_t slot, SdkPoint point, uint32_t width) {
    uint32_t style = sdk_style_caption;
    uint32_t inner = inner_width(width);
    SdkSize measured = sdk_text_size(node, slot, style, 0);
    SdkPoint spot = sdk_point(sdk_left(point) + pos_centered(width, pos_less(sdk_width(measured), inner)), sdk_top(point));
    sdk_text_draw_width(node, slot, spot, style | sdk_text_one_line | inner << sdk_text_width_shift);
    return sdk_height(measured);
}

static uint32_t paint_label(SdkNode node, SdkPoint point, uint32_t width, uint32_t room) {
    uint32_t style = disabled(node) ? sdk_style_placeholder : sdk_style_body;
    uint32_t inner = inner_width(width);
    SdkSize single = sdk_text_size(node, pos_product_tile_label, style, 0);
    uint32_t line = sdk_height(single);
    SdkSize wrapped = room != 0 ? sdk_text_size(node, pos_product_tile_label, style, inner) : single;
    bool two = line > 0 && sdk_height(wrapped) == line * pos_halves;
    two = two && room >= line + badge_bottom(node, width) && words_fit(node, style, inner);
    SdkSize shown = two ? wrapped : single;
    SdkPoint spot = sdk_point(sdk_left(point) + pos_centered(width, pos_less(sdk_width(shown), inner)), sdk_top(point) - (two ? line : 0));
    sdk_text_draw_width(node, pos_product_tile_label, spot, style | (two ? 0 : sdk_text_one_line) | inner << sdk_text_width_shift);
    return line;
}

static void paint_badge(SdkNode node, SdkPoint point, uint32_t width) {
    if (sdk_text_length(node, pos_product_tile_badge) == 0) {
        return;
    }
    uint32_t inset = sdk_token(sdk_token_gap) / pos_halves;
    SdkSize text = sdk_text_size(node, pos_product_tile_badge, sdk_style_inverse, width);
    uint32_t pill = pos_more(sdk_width(text) + inset * pos_halves, sdk_height(text));
    SdkPoint corner = sdk_point(sdk_left(point) + width - pos_less(width, pill + inset), sdk_top(point) + inset);
    sdk_rect(corner, sdk_size(pill, sdk_height(text)), sdk_box_button_primary);
    SdkPoint spot = sdk_point(sdk_left(corner) + pos_centered(pill, sdk_width(text)), sdk_top(corner));
    sdk_text_draw_width(node, pos_product_tile_badge, spot, sdk_style_inverse | width << sdk_text_width_shift);
}

static void expose(SdkNode node) {
    sdk_scratch_clear();
    pos_put_slot(node, pos_product_tile_label);
    pos_put_text(", ");
    pos_put_slot(node, pos_product_tile_price);
    sdk_a11y(node, sdk_role_button, sdk_ref_scratch);
    sdk_a11y_state(node, disabled(node) ? sdk_a11y_disabled : 0, sdk_slot_count);
    if (sdk_text_length(node, pos_product_tile_badge) > 0) {
        sdk_a11y_description(node, pos_product_tile_badge);
    }
}

void pos_tile_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t states = disabled(node) ? sdk_variant_disabled | (pos_states(node) & sdk_variant_focused) : pos_states(node);
    sdk_rect(point, size, sdk_box_button | states << sdk_variant_shift | sdk_rect_eases);
    uint32_t top = sdk_top(point) + padding;
    int32_t sign = shared_icon_of(sdk_number(node, pos_product_tile_icon));
    if (sign != shared_icon_none) {
        sdk_icon(sdk_point(sdk_left(point) + pos_centered(sdk_width(size), icon), top), sdk_size(icon, icon), (uint32_t)sign, sdk_style_body);
    }
    top += icon + sdk_token(sdk_token_gap);
    uint32_t room = sign == shared_icon_none ? top - sdk_top(point) : 0;
    top += paint_label(node, sdk_point(sdk_left(point), top), sdk_width(size), room);
    centered_text(node, pos_product_tile_price, sdk_point(sdk_left(point), top), sdk_width(size));
    paint_badge(node, point, sdk_width(size));
    if (!disabled(node)) {
        sdk_focus(node, point, size);
    }
    expose(node);
}

uint32_t pos_tile_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (disabled(node)) {
        return 0;
    }
    if (pos_activates(kind, argument)) {
        (void)sdk_action(node, pos_product_tile_action);
        return 1;
    }
    return kind == sdk_event_press ? 1 : 0;
}

void pos_grid_constrain(SdkNode node, SdkSize max) {
    uint32_t width = pos_fill(max, pos_tile_width);
    uint32_t cell = pos_grid_cell(width, grid_columns(node, width), sdk_token(sdk_token_gap));
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_constrain(sdk_child(node, i), sdk_size(cell, sdk_height(max)));
    }
}

static uint32_t row_height(SdkNode node) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height = pos_more(height, sdk_height(sdk_child_size(sdk_child(node, i))));
    }
    return height;
}

SdkSize pos_grid_measure(SdkNode node, SdkSize max) {
    uint32_t width = pos_fill(max, pos_tile_width);
    uint32_t rows = pos_grid_rows(sdk_child_count(node), grid_columns(node, width));
    uint32_t gaps = rows > 0 ? (rows - 1) * sdk_token(sdk_token_gap) : 0;
    return sdk_size(width, rows * row_height(node) + gaps);
}

void pos_grid_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t columns = grid_columns(node, sdk_width(size));
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t cell = pos_grid_cell(sdk_width(size), columns, gap);
    uint32_t height = row_height(node);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkPoint spot = sdk_point(sdk_left(point) + i % columns * (cell + gap), sdk_top(point) + i / columns * (height + gap));
        sdk_place(sdk_child(node, i), spot, sdk_size(cell, height));
    }
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
}
