#include "parts.h"

static uint32_t item_box(SdkNode node) {
    return sdk_box_button_borderless | overlay_states(node) << sdk_variant_shift;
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

static uint32_t item_style(SdkNode node) {
    return overlay_shown(node, overlay_menu_item_destructive) ? sdk_style_error : sdk_style_body;
}

static void paint_icon(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t mark = overlay_choice(node, overlay_menu_item_icon, overlay_icon_count);
    SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + overlay_centered(sdk_height(size), icon));
    sdk_icon(corner, sdk_size(icon, icon), mark, item_style(node));
}

void overlay_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t top = sdk_top(point) + overlay_centered(sdk_height(size), line);
    SdkSize shortcut = sdk_text_size(node, overlay_menu_item_shortcut, sdk_style_caption, 0);
    sdk_rect(point, size, item_box(node));
    if (sdk_number(node, overlay_menu_item_icon) > 0) {
        paint_icon(node, sdk_point(sdk_left(point) + padding, sdk_top(point)), size);
    }
    sdk_text_draw(node, overlay_menu_item_label, sdk_point(sdk_left(point) + padding + lead_width(node), top), item_style(node));
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t tail = padding + sdk_width(shortcut);
    sdk_text_draw(node, overlay_menu_item_shortcut, sdk_point(right > tail ? right - tail : sdk_left(point), top), sdk_style_caption);
    sdk_focus(node, point, size);
    sdk_shortcut(node, overlay_menu_item_shortcut);
    sdk_a11y(node, sdk_role_menuitem, overlay_menu_item_label);
}

static void close_menu(SdkNode node) {
    SdkNode menu = sdk_parent(node);
    if (sdk_kind(menu) == overlay_menu) {
        sdk_write_flag(menu, overlay_menu_open, 0);
    } else if (sdk_kind(menu) == overlay_context_menu) {
        sdk_set_state(menu, 0);
    }
}

static uint32_t item_index(SdkNode menu, SdkNode node) {
    uint32_t index = 1;
    while (index < sdk_child_count(menu) && sdk_child(menu, index) != node) {
        index++;
    }
    return index;
}

static SdkNode item_after(SdkNode menu, uint32_t from, bool back) {
    uint32_t count = sdk_child_count(menu);
    uint32_t span = count - 1;
    for (uint32_t step = 1; step <= span; step++) {
        uint32_t offset = back ? span - step % span : step;
        SdkNode child = sdk_child(menu, 1 + (from - 1 + offset) % span);
        if (sdk_kind(child) == overlay_menu_item) {
            return child;
        }
    }
    return sdk_node_none;
}

static uint32_t stepped(SdkNode node, uint32_t key) {
    SdkNode menu = sdk_parent(node);
    bool edge = key == sdk_key_home || key == sdk_key_end;
    uint32_t from = edge ? (key == sdk_key_home ? sdk_child_count(menu) - 1 : 1) : item_index(menu, node);
    SdkNode next = item_after(menu, from, key == sdk_key_up || key == sdk_key_end);
    if (next != sdk_node_none) {
        sdk_focus_move(next);
    }
    return 1;
}

static bool steps(uint32_t kind, uint32_t key) {
    bool vertical = key == sdk_key_up || key == sdk_key_down || key == sdk_key_home || key == sdk_key_end;
    return kind == sdk_event_key && vertical;
}

uint32_t overlay_item_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (steps(kind, argument) && sdk_child_count(sdk_parent(node)) > 1) {
        return stepped(node, argument);
    }
    bool activate = overlay_activates(node, kind, argument);
    if (activate) {
        sdk_action(node, overlay_menu_item_action);
        close_menu(node);
    }
    return activate || kind == sdk_event_press ? 1 : 0;
}

static uint32_t toast_icon(SdkNode node) {
    switch (sdk_number(node, overlay_toast_variant)) {
    case overlay_toast_variant_success: return overlay_icon_check;
    case overlay_toast_variant_warning: return overlay_icon_warning;
    case overlay_toast_variant_error: return overlay_icon_error;
    default: return overlay_icon_info;
    }
}

static bool urgent(SdkNode node) {
    return sdk_number(node, overlay_toast_variant) == overlay_toast_variant_error;
}

static bool closable(SdkNode node) {
    return sdk_number(node, overlay_toast_duration) <= 0;
}

static uint32_t close_room(SdkNode node) {
    return closable(node) ? sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap) : 0;
}

static bool on_close(SdkNode node, uint32_t where) {
    uint32_t width = sdk_width(overlay_toast_measure(node, sdk_child_size(node)));
    uint32_t reach = sdk_token(sdk_token_card_padding) + sdk_token(sdk_token_icon_size);
    return closable(node) && sdk_left(where) + reach >= width;
}

void overlay_toast_constrain(SdkNode node, SdkSize max) {
    if (overlay_live(node, overlay_toast_open, max)) {
        sdk_overlay(node, sdk_overlay_toast);
    }
}

static uint32_t toast_message_width(SdkNode node, uint32_t width) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t taken = sdk_token(sdk_token_card_padding) * overlay_halves + sdk_token(sdk_token_icon_size) + gap + close_room(node);
    if (sdk_text_length(node, overlay_toast_action_label) > 0) {
        taken += sdk_width(sdk_text_size(node, overlay_toast_action_label, sdk_style_link, 0)) + gap;
    }
    return width > taken ? width - taken : 0;
}

SdkSize overlay_toast_measure(SdkNode node, SdkSize max) {
    if (!overlay_live(node, overlay_toast_open, max)) {
        return 0;
    }
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t width = overlay_bounded(max, overlay_toast_width);
    uint32_t text = toast_message_width(node, width);
    SdkSize message = sdk_text_size(node, overlay_toast_message, sdk_style_body, text);
    uint32_t height = overlay_more(sdk_height(message), sdk_token(sdk_token_icon_size)) + padding * overlay_halves;
    return sdk_size(width, height);
}

static void paint_toast_action(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    SdkSize label = sdk_text_size(node, overlay_toast_action_label, sdk_style_link, 0);
    uint32_t right = sdk_left(point) + sdk_width(size) - close_room(node);
    uint32_t left = right > padding + sdk_width(label) ? right - padding - sdk_width(label) : sdk_left(point);
    sdk_text_draw(node, overlay_toast_action_label, sdk_point(left, sdk_top(point) + padding), sdk_style_link);
}

static void toast_card(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    sdk_rect(point, size, sdk_box_card);
    SdkPoint content = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding);
    sdk_icon(content, sdk_size(icon, icon), toast_icon(node), urgent(node) ? sdk_style_error : sdk_style_body);
    SdkPoint text = sdk_point(sdk_left(content) + icon + sdk_token(sdk_token_gap), sdk_top(content));
    sdk_text_draw_width(node, overlay_toast_message, text, sdk_style_body | toast_message_width(node, sdk_width(size)) << sdk_text_width_shift);
    paint_toast_action(node, point, size);
    if (closable(node)) {
        SdkPoint corner = sdk_point(sdk_left(point) + sdk_width(size) - padding - icon, sdk_top(content));
        sdk_icon(corner, sdk_size(icon, icon), overlay_icon_close, sdk_style_body);
    }
    sdk_focus(node, point, size);
    sdk_a11y(node, urgent(node) ? sdk_role_alert : sdk_role_status, overlay_toast_message);
    if (sdk_text_length(node, overlay_toast_action_label) > 0) {
        sdk_a11y_description(node, overlay_toast_action_label);
    }
    sdk_a11y_state(node, urgent(node) ? sdk_a11y_live_assertive : sdk_a11y_live_polite, sdk_slot_count);
}

static bool expired(SdkNode node, SdkPoint point, SdkSize card) {
    uint32_t now = sdk_now_ms() + 1;
    int32_t duration = sdk_number(node, overlay_toast_duration);
    if (duration <= 0 || sdk_hovered(node) != 0 || sdk_focused(node) != 0 || sdk_covered(point, card) != 0) {
        overlay_settle(node, 0);
        return false;
    }
    if (sdk_state(node) == 0) {
        overlay_settle(node, now);
    }
    uint32_t elapsed = now - sdk_state(node);
    if (elapsed >= (uint32_t)duration) {
        sdk_write_flag(node, overlay_toast_open, 0);
        return true;
    }
    sdk_wake_after(node, (uint32_t)duration - elapsed);
    return false;
}

void overlay_toast_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize card = overlay_toast_measure(node, size);
    if (card == 0) {
        overlay_settle(node, 0);
        return;
    }
    uint32_t margin = sdk_token(sdk_token_padding);
    uint32_t bottom = sdk_top(point) + sdk_height(size);
    uint32_t top = bottom > sdk_height(card) + margin ? bottom - sdk_height(card) - margin : sdk_top(point);
    SdkPoint corner = sdk_point(sdk_left(point) + overlay_centered(sdk_width(size), sdk_width(card)), top);
    if (!expired(node, corner, card)) {
        toast_card(node, corner, card);
    }
}

static bool close_released(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind != sdk_event_release) {
        return false;
    }
    bool pressed_on_close = sdk_anchor(node) != 0;
    sdk_set_anchor(node, 0);
    return pressed_on_close && argument != 0;
}

uint32_t overlay_toast_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press) {
        sdk_set_anchor(node, on_close(node, argument) ? 1 : 0);
        return 1;
    }
    bool close = close_released(node, kind, argument);
    bool chosen = !close && overlay_activates(node, kind, argument) && sdk_text_length(node, overlay_toast_action_label) > 0;
    if (chosen) {
        sdk_action(node, overlay_toast_action);
    }
    if (chosen || close || kind == sdk_event_dismiss) {
        sdk_write_flag(node, overlay_toast_open, 0);
        return 1;
    }
    return 0;
}
