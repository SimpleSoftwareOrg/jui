#include "parts.h"

static SdkSize row_size(SdkNode node) {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t gap = sdk_token(sdk_token_gap);
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        SdkSize button = sdk_child_size(sdk_child(node, i));
        width += sdk_width(button) + (i > 1 ? gap : 0);
        height = overlay_more(height, sdk_height(button));
    }
    return sdk_size(width, height);
}

static SdkSize column_size(SdkNode node) {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t gap = sdk_token(sdk_token_gap);
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        SdkSize button = sdk_child_size(sdk_child(node, i));
        height += sdk_height(button) + (i > 1 ? gap : 0);
        width = overlay_more(width, sdk_width(button));
    }
    return sdk_size(width, height);
}

static uint32_t body_height(SdkNode node) {
    return sdk_child_count(node) > 0 ? sdk_height(sdk_child_size(sdk_child(node, 0))) : 0;
}

static uint32_t inset(uint32_t width) {
    uint32_t padding = sdk_token(sdk_token_card_padding) * overlay_halves;
    return width > padding ? width - padding : 0;
}

static uint32_t dialog_width(SdkSize max) {
    return inset(overlay_bounded(max, overlay_dialog_width + sdk_token(sdk_token_card_padding) * overlay_halves));
}

static bool stacks(SdkNode node, uint32_t width) {
    return sdk_width(row_size(node)) > inset(width);
}

static SdkSize actions_size(SdkNode node, uint32_t width) {
    return stacks(node, width) ? column_size(node) : row_size(node);
}

static void constrain_children(SdkNode node, SdkSize max) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_constrain(sdk_child(node, i), max);
    }
}

static bool lifted(SdkNode node, uint32_t slot, SdkSize max) {
    if (!overlay_live(node, slot, max)) {
        overlay_hide_from(node, 0);
        return false;
    }
    sdk_overlay(node, sdk_overlay_modal);
    sdk_focus_scope(node, 1);
    return true;
}

void overlay_dialog_constrain(SdkNode node, SdkSize max) {
    if (lifted(node, overlay_dialog_open, max)) {
        constrain_children(node, sdk_size(inset(dialog_width(max)), sdk_height(max)));
    }
}

SdkSize overlay_dialog_measure(SdkNode node, SdkSize max) {
    if (!overlay_live(node, overlay_dialog_open, max)) {
        return 0;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t actions = sdk_height(actions_size(node, dialog_width(max)));
    uint32_t footer = actions > 0 ? sdk_token(sdk_token_gap) * overlay_halves + actions : 0;
    uint32_t height = padding * overlay_halves + overlay_heading(node, overlay_dialog_title, inset(dialog_width(max))) + body_height(node) + footer;
    return sdk_size(dialog_width(max), height);
}

static void place_row(SdkNode node, uint32_t right, uint32_t top) {
    uint32_t left = right > sdk_width(row_size(node)) ? right - sdk_width(row_size(node)) : 0;
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        SdkSize button = sdk_child_size(sdk_child(node, i));
        sdk_place(sdk_child(node, i), sdk_point(left, top), button);
        left += sdk_width(button) + sdk_token(sdk_token_gap);
    }
}

static void place_column(SdkNode node, uint32_t right, uint32_t top) {
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        SdkSize button = sdk_child_size(sdk_child(node, i));
        uint32_t left = right > sdk_width(button) ? right - sdk_width(button) : 0;
        sdk_place(sdk_child(node, i), sdk_point(left, top), button);
        top += sdk_height(button) + sdk_token(sdk_token_gap);
    }
}

static void place_actions(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    SdkSize actions = actions_size(node, sdk_width(size));
    uint32_t right = sdk_left(point) + inset(sdk_width(size)) + padding;
    uint32_t top = sdk_top(point) + sdk_height(size) - padding - sdk_height(actions);
    if (stacks(node, sdk_width(size))) {
        place_column(node, right, top);
        return;
    }
    place_row(node, right, top);
}

static void dialog_card(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    sdk_rect(point, size, sdk_box_card);
    sdk_overlay_box(node, point, size, sdk_box_card);
    SdkPoint content = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding);
    uint32_t inner = inset(sdk_width(size));
    sdk_text_draw_width(node, overlay_dialog_title, content, sdk_style_strong | inner << sdk_text_width_shift);
    if (sdk_child_count(node) > 0) {
        SdkPoint body = sdk_point(sdk_left(content), sdk_top(content) + overlay_heading(node, overlay_dialog_title, inner));
        sdk_place(sdk_child(node, 0), body, sdk_size(inner, body_height(node)));
    }
    place_actions(node, point, size);
}

void overlay_dialog_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize card = overlay_dialog_measure(node, size);
    if (card == 0) {
        overlay_hide_from(node, 0);
        return;
    }
    card = sdk_size(sdk_width(card), overlay_less(sdk_height(card), sdk_height(size)));
    uint32_t left = sdk_left(point) + overlay_centered(sdk_width(size), sdk_width(card));
    dialog_card(node, sdk_point(left, sdk_top(point) + overlay_centered(sdk_height(size), sdk_height(card))), card);
    sdk_a11y(node, sdk_role_dialog, overlay_dialog_title);
}

uint32_t overlay_dialog_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!overlay_closing(kind, argument)) {
        return 0;
    }
    if (!overlay_shown(node, overlay_dialog_persistent)) {
        sdk_write_flag(node, overlay_dialog_open, 0);
    }
    return 1;
}

static bool sheet_beside(SdkNode node) {
    return sdk_number(node, overlay_sheet_side) == overlay_sheet_side_end;
}

static uint32_t spared(uint32_t length) {
    uint32_t left = length > overlay_touch_target ? length - overlay_touch_target : 0;
    return length < sdk_pack_mask ? left : length;
}

static SdkSize sheet_room(SdkNode node, SdkSize max) {
    if (sheet_beside(node)) {
        return sdk_size(overlay_less(spared(sdk_width(max)), overlay_sheet_width), sdk_height(max));
    }
    return sdk_size(sdk_width(max), spared(sdk_height(max)));
}

static SdkSize sheet_inner(SdkNode node, SdkSize max) {
    SdkSize room = sheet_room(node, max);
    return sdk_size(inset(sdk_width(room)), sdk_height(room));
}

void overlay_sheet_constrain(SdkNode node, SdkSize max) {
    if (lifted(node, overlay_sheet_open, max)) {
        constrain_children(node, sheet_inner(node, max));
    }
}

SdkSize overlay_sheet_measure(SdkNode node, SdkSize max) {
    if (!overlay_live(node, overlay_sheet_open, max)) {
        return 0;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding) * overlay_halves;
    SdkSize stack = sdk_stack_measure(node, sheet_inner(node, max), overlay_column());
    uint32_t height = padding + overlay_heading(node, overlay_sheet_title, sdk_width(sheet_inner(node, max))) + sdk_height(stack);
    bool tall = sheet_beside(node) && sdk_height(max) < sdk_pack_mask;
    uint32_t width = sdk_width(sheet_room(node, max));
    return sdk_size(width < sdk_pack_mask ? width : sdk_width(stack) + padding, tall ? sdk_height(max) : height);
}

static void sheet_panel(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t across = inset(sdk_width(size));
    uint32_t heading = overlay_heading(node, overlay_sheet_title, across);
    sdk_rect(point, size, sdk_box_card);
    sdk_overlay_box(node, point, size, sdk_box_card);
    SdkPoint title = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding);
    sdk_text_draw_width(node, overlay_sheet_title, title, sdk_style_strong | across << sdk_text_width_shift);
    SdkPoint content = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding + heading);
    uint32_t height = inset(sdk_height(size));
    SdkSize inner = sdk_size(across, height > heading ? height - heading : 0);
    sdk_stack_place(node, content, inner, overlay_column());
}

void overlay_sheet_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize panel = overlay_sheet_measure(node, size);
    if (panel == 0) {
        overlay_hide_from(node, 0);
        return;
    }
    SdkSize room = sheet_room(node, size);
    panel = sdk_size(overlay_less(sdk_width(panel), sdk_width(room)), overlay_less(sdk_height(panel), sdk_height(room)));
    uint32_t left = sdk_left(point) + (sheet_beside(node) ? sdk_width(size) - sdk_width(panel) : 0);
    uint32_t top = sdk_top(point) + (sheet_beside(node) ? 0 : sdk_height(size) - sdk_height(panel));
    sheet_panel(node, sdk_point(left, top), panel);
    sdk_a11y(node, sdk_role_dialog, overlay_sheet_title);
}

uint32_t overlay_sheet_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!overlay_closing(kind, argument)) {
        return 0;
    }
    sdk_write_flag(node, overlay_sheet_open, 0);
    return 1;
}
