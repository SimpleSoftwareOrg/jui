#include "parts.h"

static SdkSize actions_size(SdkNode node) {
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

static uint32_t body_height(SdkNode node) {
    return sdk_child_count(node) > 0 ? sdk_height(sdk_child_size(sdk_child(node, 0))) : 0;
}

SdkSize overlay_dialog_measure(SdkNode node, SdkSize max) {
    if (!overlay_shown(node, overlay_dialog_open)) {
        return 0;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t actions = sdk_height(actions_size(node));
    uint32_t footer = actions > 0 ? sdk_token(sdk_token_gap) * overlay_halves + actions : 0;
    uint32_t height = padding * overlay_halves + overlay_heading(node, overlay_dialog_title) + body_height(node) + footer;
    return sdk_size(overlay_bounded(max, overlay_dialog_width), height);
}

static void place_actions(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    SdkSize actions = actions_size(node);
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t left = right > padding + sdk_width(actions) ? right - padding - sdk_width(actions) : sdk_left(point);
    uint32_t top = sdk_top(point) + sdk_height(size) - padding - sdk_height(actions);
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        SdkSize button = sdk_child_size(sdk_child(node, i));
        sdk_place(sdk_child(node, i), sdk_point(left, top), button);
        left += sdk_width(button) + sdk_token(sdk_token_gap);
    }
}

void overlay_dialog_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!overlay_shown(node, overlay_dialog_open)) {
        overlay_hide_from(node, 0);
        return;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t inner = sdk_width(size) > padding * overlay_halves ? sdk_width(size) - padding * overlay_halves : 0;
    overlay_layer(node, overlay_layer_modal);
    overlay_trap(node);
    sdk_rect(point, size, sdk_box_card);
    SdkPoint content = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding);
    sdk_text_draw(node, overlay_dialog_title, content, sdk_style_strong);
    if (sdk_child_count(node) > 0) {
        SdkPoint body = sdk_point(sdk_left(content), sdk_top(content) + overlay_heading(node, overlay_dialog_title));
        sdk_place(sdk_child(node, 0), body, sdk_size(inner, body_height(node)));
    }
    place_actions(node, point, size);
    sdk_a11y(node, sdk_role_dialog, overlay_dialog_title);
}

uint32_t overlay_dialog_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!overlay_escape(kind, argument) || overlay_shown(node, overlay_dialog_persistent)) {
        return 0;
    }
    sdk_write_flag(node, overlay_dialog_open, 0);
    return 1;
}

static bool sheet_beside(SdkNode node) {
    return sdk_number(node, overlay_sheet_side) == overlay_sheet_side_end;
}

static SdkSize sheet_inner(SdkNode node, SdkSize max) {
    uint32_t padding = sdk_token(sdk_token_card_padding) * overlay_halves;
    uint32_t width = sheet_beside(node) ? overlay_bounded(max, overlay_sheet_width) : sdk_width(max);
    return sdk_size(width > padding ? width - padding : 0, sdk_height(max));
}

SdkSize overlay_sheet_measure(SdkNode node, SdkSize max) {
    if (!overlay_shown(node, overlay_sheet_open)) {
        return 0;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding) * overlay_halves;
    SdkSize stack = sdk_stack_measure(node, sheet_inner(node, max), overlay_column());
    uint32_t height = padding + overlay_heading(node, overlay_sheet_title) + sdk_height(stack);
    bool tall = sheet_beside(node) && sdk_height(max) < sdk_pack_mask;
    uint32_t width = sheet_beside(node) ? overlay_bounded(max, overlay_sheet_width) : sdk_width(max);
    return sdk_size(width < sdk_pack_mask ? width : sdk_width(stack) + padding, tall ? sdk_height(max) : height);
}

void overlay_sheet_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!overlay_shown(node, overlay_sheet_open)) {
        overlay_hide_from(node, 0);
        return;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t heading = overlay_heading(node, overlay_sheet_title);
    overlay_layer(node, overlay_layer_modal);
    overlay_trap(node);
    sdk_rect(point, size, sdk_box_card);
    sdk_text_draw(node, overlay_sheet_title, sdk_point(sdk_left(point) + padding, sdk_top(point) + padding), sdk_style_strong);
    SdkPoint content = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding + heading);
    uint32_t inset = padding * overlay_halves;
    uint32_t width = sdk_width(size) > inset ? sdk_width(size) - inset : 0;
    SdkSize inner = sdk_size(width, sdk_height(size) > inset + heading ? sdk_height(size) - inset - heading : 0);
    sdk_stack_place(node, content, inner, overlay_column());
    sdk_a11y(node, sdk_role_dialog, overlay_sheet_title);
}

uint32_t overlay_sheet_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!overlay_escape(kind, argument)) {
        return 0;
    }
    sdk_write_flag(node, overlay_sheet_open, 0);
    return 1;
}
