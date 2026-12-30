#include "parts.h"
#include "packages/shared/shared.h"

static uint32_t item_box(SdkNode node) {
    return sdk_box_button_borderless | overlay_states(node) << sdk_variant_shift;
}

static uint32_t lead_width(SdkNode node) {
    bool shown = shared_icon_of(sdk_number(node, overlay_menu_item_icon)) != shared_icon_none;
    return shown ? sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap) : 0;
}

static uint32_t label_height(SdkNode node, uint32_t width) {
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t height = width > 0 ? sdk_height(sdk_text_size(node, overlay_menu_item_label, sdk_style_body, width)) : 0;
    return overlay_more(height, line);
}

SdkSize overlay_item_measure(SdkNode node, SdkSize max) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t fixed = padding * overlay_halves + lead_width(node);
    SdkSize label = sdk_text_size(node, overlay_menu_item_label, sdk_style_body, 0);
    SdkSize shortcut = sdk_text_size(node, overlay_menu_item_shortcut, sdk_style_caption, 0);
    uint32_t tail = sdk_width(shortcut) > 0 ? sdk_width(shortcut) + padding : 0;
    uint32_t room = sdk_width(max) > fixed ? sdk_width(max) - fixed : 0;
    uint32_t extra = label_height(node, room) - sdk_token(sdk_token_line_height_body);
    return sdk_size(fixed + sdk_width(label) + tail, sdk_token(sdk_token_control_height) + extra);
}

static uint32_t item_style(SdkNode node) {
    return overlay_shown(node, overlay_menu_item_destructive) ? sdk_style_error : sdk_style_body;
}

static void paint_icon(SdkNode node, SdkPoint point, SdkSize size, uint32_t sign) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + overlay_centered(sdk_height(size), icon));
    sdk_icon(corner, sdk_size(icon, icon), sign, item_style(node));
}

static void paint_words(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t shortcut = sdk_width(sdk_text_size(node, overlay_menu_item_shortcut, sdk_style_caption, 0));
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t start = sdk_left(point) + padding + lead_width(node);
    uint32_t tail = padding + shortcut;
    uint32_t end = start + tail + (shortcut > 0 ? padding : 0);
    uint32_t label = shortcut > 0 ? sdk_width(sdk_text_size(node, overlay_menu_item_label, sdk_style_body, 0)) : 0;
    bool fits = shortcut > 0 && right >= end && label <= right - end;
    uint32_t stop = fits ? end : start + padding;
    uint32_t inner = right > stop ? right - stop : 0;
    uint32_t height = fits ? line : label_height(node, inner);
    uint32_t top = sdk_top(point) + overlay_centered(sdk_height(size), height);
    uint32_t mode = height > line ? 0 : sdk_text_one_line;
    sdk_text_draw_width(node, overlay_menu_item_label, sdk_point(start, top), item_style(node) | mode | inner << sdk_text_width_shift);
    if (fits) {
        sdk_text_draw_width(node, overlay_menu_item_shortcut, sdk_point(right - tail, top), sdk_style_caption | sdk_text_one_line | sdk_text_uncut);
    }
}

void overlay_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, item_box(node));
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
    int32_t sign = shared_icon_of(sdk_number(node, overlay_menu_item_icon));
    if (sign != shared_icon_none) {
        paint_icon(node, sdk_point(sdk_left(point) + sdk_token(sdk_token_control_padding), sdk_top(point)), size, (uint32_t)sign);
    }
    paint_words(node, point, size);
    sdk_focus(node, point, size);
    sdk_shortcut(node, overlay_menu_item_shortcut);
    sdk_a11y(node, sdk_role_menuitem, overlay_menu_item_label);
    if (sdk_text_length(node, overlay_menu_item_shortcut) > 0) {
        sdk_a11y_description(node, overlay_menu_item_shortcut);
    }
}

static void close_menu(SdkNode node) {
    SdkNode menu = sdk_parent(node);
    if (sdk_kind(menu) == overlay_menu) {
        sdk_history_quiet(menu);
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

static uint32_t typed(SdkNode node, uint32_t letter) {
    SdkNode menu = sdk_parent(node);
    uint32_t span = sdk_child_count(menu) - 1;
    uint8_t want[shared_letter_bytes];
    uint32_t length = shared_letter_fold(menu, letter, want);
    uint32_t from = item_index(menu, node);
    if (length == 0) {
        return 0;
    }
    for (uint32_t step = 1; step <= span; step++) {
        SdkNode child = sdk_child(menu, 1 + (from - 1 + step) % span);
        if (sdk_kind(child) == overlay_menu_item && shared_starts_with(child, overlay_menu_item_label, want, length)) {
            sdk_focus_move(child);
            return 1;
        }
    }
    return 0;
}

uint32_t overlay_item_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (steps(kind, argument) && sdk_child_count(sdk_parent(node)) > 1) {
        return stepped(node, argument);
    }
    if (kind == sdk_event_text && sdk_child_count(sdk_parent(node)) > 1) {
        return typed(node, argument);
    }
    bool activate = overlay_activates(node, kind, argument);
    if (activate) {
        (void)sdk_action(node, overlay_menu_item_action);
        close_menu(node);
    }
    return activate || kind == sdk_event_press ? 1 : 0;
}
