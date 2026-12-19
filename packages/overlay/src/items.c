#include "parts.h"

static uint32_t item_box(SdkNode node) {
    uint32_t state = sdk_state(node) != 0 ? sdk_variant_pressed : 0;
    state |= sdk_focused(node) != 0 ? sdk_variant_focused : 0;
    return sdk_box_button_borderless | state << sdk_variant_shift;
}

static uint32_t lead_width(SdkNode node) {
    return sdk_number(node, overlay_menu_item_icon) > 0 ? sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap) : 0;
}

SdkSize overlay_item_measure(SdkNode node, SdkSize max) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    SdkSize label = sdk_text_size(node, overlay_menu_item_label, sdk_style_body, 0);
    SdkSize shortcut = sdk_text_size(node, overlay_menu_item_shortcut, sdk_style_caption, 0);
    uint32_t tail = sdk_width(shortcut) > 0 ? sdk_width(shortcut) + padding : 0;
    (void)max;
    return sdk_size(padding * overlay_halves + lead_width(node) + sdk_width(label) + tail, sdk_token(sdk_token_control_height));
}

static void paint_icon(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t mark = overlay_choice(node, overlay_menu_item_icon, overlay_icon_count) + 1;
    SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + overlay_centered(sdk_height(size), icon));
    sdk_icon(corner, sdk_size(icon, icon), mark, sdk_style_body);
}

void overlay_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t top = sdk_top(point) + overlay_centered(sdk_height(size), line);
    SdkSize shortcut = sdk_text_size(node, overlay_menu_item_shortcut, sdk_style_caption, 0);
    uint32_t style = overlay_shown(node, overlay_menu_item_destructive) ? sdk_style_strong : sdk_style_body;
    sdk_rect(point, size, item_box(node));
    if (sdk_number(node, overlay_menu_item_icon) > 0) {
        paint_icon(node, sdk_point(sdk_left(point) + padding, sdk_top(point)), size);
    }
    sdk_text_draw(node, overlay_menu_item_label, sdk_point(sdk_left(point) + padding + lead_width(node), top), style);
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t tail = padding + sdk_width(shortcut);
    sdk_text_draw(node, overlay_menu_item_shortcut, sdk_point(right > tail ? right - tail : sdk_left(point), top), sdk_style_caption);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_button, overlay_menu_item_label);
}

uint32_t overlay_item_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool activate = overlay_activates(node, kind, argument);
    if (activate) {
        sdk_action(node, overlay_menu_item_action);
    }
    return activate || kind == sdk_event_press ? 1 : 0;
}

static uint32_t toast_icon(SdkNode node) {
    switch (sdk_number(node, overlay_toast_variant)) {
    case overlay_toast_variant_success: return overlay_icon_check;
    case overlay_toast_variant_warning: return overlay_icon_error;
    case overlay_toast_variant_error: return overlay_icon_error;
    default: return overlay_icon_info;
    }
}

SdkSize overlay_toast_measure(SdkNode node, SdkSize max) {
    if (!overlay_shown(node, overlay_toast_open)) {
        return 0;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t width = overlay_bounded(max, overlay_toast_width);
    uint32_t text = width > padding * overlay_halves ? width - padding * overlay_halves : 0;
    SdkSize message = sdk_text_size(node, overlay_toast_message, sdk_style_body, text);
    uint32_t height = overlay_more(sdk_height(message), sdk_token(sdk_token_icon_size)) + padding * overlay_halves;
    return sdk_size(width, height);
}

static void paint_toast_action(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    SdkSize label = sdk_text_size(node, overlay_toast_action_label, sdk_style_link, 0);
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t left = right > padding + sdk_width(label) ? right - padding - sdk_width(label) : sdk_left(point);
    sdk_text_draw(node, overlay_toast_action_label, sdk_point(left, sdk_top(point) + padding), sdk_style_link);
}

void overlay_toast_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!overlay_shown(node, overlay_toast_open)) {
        return;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    overlay_layer(node, overlay_layer_toast);
    sdk_rect(point, size, sdk_box_card);
    SdkPoint content = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding);
    sdk_icon(content, sdk_size(icon, icon), toast_icon(node), sdk_style_body);
    SdkPoint text = sdk_point(sdk_left(content) + icon + sdk_token(sdk_token_gap), sdk_top(content));
    sdk_text_draw(node, overlay_toast_message, text, sdk_style_body);
    paint_toast_action(node, point, size);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_text, overlay_toast_message);
}

uint32_t overlay_toast_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool expired = sdk_number(node, overlay_toast_duration) > 0 &&
                   overlay_elapsed(node) >= (uint32_t)sdk_number(node, overlay_toast_duration);
    bool chosen = overlay_activates(node, kind, argument) && sdk_text_length(node, overlay_toast_action_label) > 0;
    if (chosen) {
        sdk_action(node, overlay_toast_action);
    }
    if (chosen || expired || overlay_escape(kind, argument)) {
        sdk_write_flag(node, overlay_toast_open, 0);
        return 1;
    }
    return kind == sdk_event_press ? 1 : 0;
}
