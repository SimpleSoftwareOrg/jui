#include "parts.h"

enum {
    tabs_width = 320,
    underline_parts = 16,
    modal_trigger = 0,
    modal_content = 1,
    pending_shift = 16,
    chosen_mask = 0xFFFF
};

uint32_t basic_tab_title(uint32_t slot, uint32_t index) {
    return sdk_option(slot, index, sdk_option_title);
}

static uint32_t tab_count(SdkNode node) {
    uint32_t titles = sdk_option_count(node, jui_basic_tabs_tabs);
    return titles > sdk_child_count(node) ? titles : sdk_child_count(node);
}

static uint32_t selected_tab(SdkNode node) {
    uint32_t count = tab_count(node);
    uint32_t chosen = sdk_state(node) & chosen_mask;
    return chosen < count ? chosen : 0;
}

void basic_tabs_constrain(SdkNode node, SdkSize max) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t height = sdk_height(max) < sdk_pack_mask && sdk_height(max) > bar ? sdk_height(max) - bar : sdk_height(max);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (i == selected_tab(node)) {
            sdk_constrain(sdk_child(node, i), sdk_size(sdk_width(max), height));
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

SdkSize basic_tabs_measure(SdkNode node, SdkSize max) {
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : tabs_width;
    uint32_t selected = selected_tab(node);
    uint32_t panel = selected < sdk_child_count(node) ? sdk_height(sdk_child_size(sdk_child(node, selected))) : 0;
    return sdk_size(width, sdk_token(sdk_token_control_height) + panel);
}

static uint32_t tab_at(SdkPoint where, uint32_t width, uint32_t count) {
    uint32_t index = width > 0 ? sdk_left(where) / width : 0;
    return index < count ? index : count - 1;
}

static uint32_t pending_or_selected(SdkNode node) {
    uint32_t pending = sdk_state(node) >> pending_shift;
    return pending > 0 ? pending - 1 : selected_tab(node);
}

static void paint_title(SdkNode node, uint32_t index, SdkPoint corner, uint32_t width) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    bool current = index == selected_tab(node);
    uint32_t title = basic_tab_title(jui_basic_tabs_tabs, index);
    SdkSize text = sdk_text_size(node, title, sdk_style_strong, 0);
    SdkPoint origin = sdk_point(sdk_left(corner) + basic_centered(width, sdk_width(text)), sdk_top(corner) + basic_centered(bar, sdk_height(text)));
    uint32_t style = current ? sdk_style_strong : sdk_style_caption;
    sdk_text_draw_width(node, title, origin, style | sdk_text_one_line | width << sdk_text_width_shift);
    if (current) {
        uint32_t thick = bar / underline_parts > 1 ? bar / underline_parts : 1;
        sdk_rect(sdk_point(sdk_left(corner), sdk_top(corner) + bar - thick), sdk_size(width, thick), sdk_box_button_primary);
    }
}

static void paint_edge(SdkPoint corner, uint32_t width, uint32_t states) {
    sdk_rect(corner, sdk_size(width, sdk_token(sdk_token_control_height)), sdk_box_button_borderless | states << sdk_variant_shift);
}

static void paint_part(SdkNode node, SdkPoint point, uint32_t hovered, uint32_t width) {
    uint32_t count = tab_count(node);
    uint32_t index = sdk_pressed(node) != 0 ? pending_or_selected(node) : hovered;
    uint32_t states = basic_states(node) & ~(uint32_t)(index == hovered ? 0 : sdk_variant_hover);
    uint32_t total = sdk_width(sdk_child_size(node));
    if ((states & sdk_variant_focused) != 0) {
        paint_edge(point, total, sdk_variant_focused);
    }
    SdkPoint corner = sdk_point(sdk_left(point) + width * index, sdk_top(point));
    paint_edge(corner, index + 1 < count ? width : total - width * index, states);
}

static void paint_bar(SdkNode node, SdkPoint point, uint32_t width, uint32_t count) {
    SdkPoint where = sdk_hover_point(node);
    sdk_hover_takes(node, 1);
    if (where == sdk_hover_none || count == 0) {
        paint_edge(point, sdk_width(sdk_child_size(node)), basic_states(node) & ~(uint32_t)sdk_variant_hover);
    } else {
        paint_part(node, point, tab_at(where, width, count), width);
    }
}

void basic_tabs_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t count = tab_count(node);
    uint32_t width = count > 0 ? sdk_width(size) / count : sdk_width(size);
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + bar - thin), sdk_size(sdk_width(size), thin), sdk_box_divider);
    for (uint32_t i = 0; i < count; i++) {
        paint_title(node, i, sdk_point(sdk_left(point) + width * i, sdk_top(point)), width);
    }
    uint32_t selected = selected_tab(node);
    if (selected < sdk_child_count(node)) {
        SdkNode panel = sdk_child(node, selected);
        uint32_t natural = sdk_height(sdk_child_size(panel));
        uint32_t room = sdk_height(size) > bar ? sdk_height(size) - bar : 0;
        sdk_place(panel, sdk_point(sdk_left(point), sdk_top(point) + bar), sdk_size(sdk_width(size), natural < room ? natural : room));
    }
    paint_bar(node, point, width, count);
    sdk_focus(node, point, sdk_size(sdk_width(size), bar));
    sdk_a11y(node, sdk_role_tablist, sdk_slot_count);
}

static uint32_t pressed_tab(SdkNode node, SdkPoint where, uint32_t count) {
    uint32_t pending = tab_at(where, sdk_width(sdk_child_size(node)) / count, count) + 1;
    sdk_set_state(node, selected_tab(node) | pending << pending_shift);
    return 1;
}

static uint32_t released_tab(SdkNode node, uint32_t inside) {
    uint32_t pending = sdk_state(node) >> pending_shift;
    uint32_t chosen = inside != 0 && pending > 0 ? pending - 1 : selected_tab(node);
    sdk_set_state(node, chosen);
    return 1;
}

uint32_t basic_tabs_event(SdkNode node, uint32_t kind, uint32_t argument) {
    uint32_t count = tab_count(node);
    uint32_t selected = selected_tab(node);
    if (kind == sdk_event_press && count > 0) {
        return pressed_tab(node, argument, count);
    }
    if (kind == sdk_event_release) {
        return released_tab(node, argument);
    }
    if (kind != sdk_event_key || (argument != sdk_key_left && argument != sdk_key_right)) {
        return 0;
    }
    uint32_t next = argument == sdk_key_left ? (selected > 0 ? selected - 1 : 0) : (selected + 1 < count ? selected + 1 : selected);
    sdk_set_state(node, next);
    return 1;
}

static bool modal_open(SdkNode node) {
    return sdk_state(node) != 0 && sdk_child_count(node) > modal_content;
}

void basic_modal_constrain(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) > modal_trigger) {
        sdk_constrain(sdk_child(node, modal_trigger), max);
    }
    if (sdk_child_count(node) <= modal_content) {
        return;
    }
    SdkNode content = sdk_child(node, modal_content);
    if (!modal_open(node) || max == 0) {
        sdk_hide(content);
        return;
    }
    sdk_overlay(content, sdk_overlay_modal);
    sdk_focus_scope(content, 1);
}

SdkSize basic_modal_measure(SdkNode node, SdkSize max) {
    (void)max;
    return sdk_child_count(node) > modal_trigger ? sdk_child_size(sdk_child(node, modal_trigger)) : 0;
}

void basic_modal_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_child_count(node) == 0) {
        return;
    }
    sdk_focus(node, point, size);
    if (sdk_hovered(node) != 0 && sdk_kind(sdk_child(node, modal_trigger)) != jui_basic_button) {
        sdk_rect(point, size, sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift);
    }
    sdk_place(sdk_child(node, modal_trigger), point, size);
    sdk_a11y(node, sdk_role_button, sdk_slot_count);
    sdk_a11y_state(node, sdk_a11y_has_expanded | (modal_open(node) ? sdk_a11y_expanded : 0), sdk_slot_count);
}

static bool modal_opens(uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    return key || (kind == sdk_event_release && argument != 0);
}

uint32_t basic_modal_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool closing = kind == sdk_event_dismiss || (kind == sdk_event_key && argument == sdk_key_escape);
    if (modal_open(node)) {
        sdk_set_state(node, closing ? 0 : 1);
        return closing ? 1 : 0;
    }
    if (kind == sdk_event_press) {
        return 1;
    }
    sdk_set_state(node, modal_opens(kind, argument) ? 1 : 0);
    return modal_open(node) ? 1 : 0;
}
