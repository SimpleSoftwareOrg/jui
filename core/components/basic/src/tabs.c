#include "parts.h"

enum {
    tabs_width = 320,
    underline_parts = 16,
    modal_trigger = 0,
    modal_content = 1
};

uint32_t basic_tab_title(uint32_t slot, uint32_t index) {
    return sdk_option(slot, index, sdk_option_label);
}

static uint32_t tab_count(SdkNode node) {
    uint32_t titles = sdk_option_count(node, jui_basic_tabs_tabs);
    return titles > sdk_child_count(node) ? titles : sdk_child_count(node);
}

static uint32_t selected_tab(SdkNode node) {
    uint32_t count = tab_count(node);
    return sdk_state(node) < count ? sdk_state(node) : 0;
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

static void paint_title(SdkNode node, uint32_t index, SdkPoint corner, uint32_t width) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    bool current = index == selected_tab(node);
    uint32_t title = basic_tab_title(jui_basic_tabs_tabs, index);
    SdkSize text = sdk_text_size(node, title, sdk_style_strong, 0);
    SdkPoint origin = sdk_point(sdk_left(corner) + basic_centered(width, sdk_width(text)), sdk_top(corner) + basic_centered(bar, sdk_height(text)));
    sdk_text_draw(node, title, origin, current ? sdk_style_strong : sdk_style_caption);
    if (current) {
        uint32_t thick = bar / underline_parts > 1 ? bar / underline_parts : 1;
        sdk_rect(sdk_point(sdk_left(corner), sdk_top(corner) + bar - thick), sdk_size(width, thick), sdk_box_button_primary);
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
        sdk_place(panel, sdk_point(sdk_left(point), sdk_top(point) + bar), sdk_size(sdk_width(size), sdk_height(sdk_child_size(panel))));
    }
    sdk_rect(point, sdk_size(sdk_width(size), bar), sdk_box_button_borderless | basic_states(node) << sdk_variant_shift);
    sdk_focus(node, point, sdk_size(sdk_width(size), bar));
    sdk_a11y(node, sdk_role_tablist, sdk_slot_count);
}

static uint32_t pressed_tab(SdkNode node, SdkPoint where, uint32_t count) {
    uint32_t width = sdk_width(sdk_child_size(node)) / count;
    uint32_t index = width > 0 ? sdk_left(where) / width : 0;
    sdk_set_state(node, index < count ? index : count - 1);
    return 1;
}

uint32_t basic_tabs_event(SdkNode node, uint32_t kind, uint32_t argument) {
    uint32_t count = tab_count(node);
    uint32_t selected = selected_tab(node);
    if (kind == sdk_event_press && count > 0) {
        return pressed_tab(node, argument, count);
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
    uint32_t padding = sdk_token(sdk_token_card_padding) * basic_halves;
    if (sdk_child_count(node) > modal_trigger) {
        sdk_constrain(sdk_child(node, modal_trigger), max);
    }
    if (sdk_child_count(node) > modal_content && !modal_open(node)) {
        sdk_hide(sdk_child(node, modal_content));
    } else if (sdk_child_count(node) > modal_content) {
        uint32_t width = sdk_width(max) < sdk_pack_mask && sdk_width(max) > padding ? sdk_width(max) - padding : sdk_width(max);
        sdk_constrain(sdk_child(node, modal_content), sdk_size(width, sdk_height(max)));
    }
}

SdkSize basic_modal_measure(SdkNode node, SdkSize max) {
    SdkSize trigger = sdk_child_count(node) > modal_trigger ? sdk_child_size(sdk_child(node, modal_trigger)) : 0;
    if (!modal_open(node)) {
        return trigger;
    }
    SdkSize content = sdk_child_size(sdk_child(node, modal_content));
    uint32_t padding = sdk_token(sdk_token_card_padding) * basic_halves;
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : sdk_width(content) + padding;
    return sdk_size(width, sdk_height(trigger) + sdk_token(sdk_token_gap) + sdk_height(content) + padding);
}

static void paint_content(SdkNode node, SdkPoint corner, SdkSize size) {
    SdkNode content = sdk_child(node, modal_content);
    uint32_t padding = sdk_token(sdk_token_card_padding);
    sdk_rect(corner, size, sdk_box_card);
    SdkPoint inside = sdk_point(sdk_left(corner) + padding, sdk_top(corner) + padding);
    sdk_place(content, inside, sdk_child_size(content));
}

void basic_modal_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_child_count(node) == 0) {
        return;
    }
    SdkNode trigger = sdk_child(node, modal_trigger);
    SdkSize opener = sdk_child_size(trigger);
    sdk_focus(node, point, opener);
    sdk_place(trigger, point, opener);
    if (modal_open(node)) {
        uint32_t top = sdk_height(opener) + sdk_token(sdk_token_gap);
        paint_content(node, sdk_point(sdk_left(point), sdk_top(point) + top), sdk_size(sdk_width(size), sdk_height(size) - top));
    }
    sdk_a11y(node, sdk_role_button, sdk_slot_count);
    sdk_a11y_state(node, sdk_a11y_has_expanded | (modal_open(node) ? sdk_a11y_expanded : 0), sdk_slot_count);
}

uint32_t basic_modal_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool activate = kind == sdk_event_press || (kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space));
    if (!activate) {
        return 0;
    }
    sdk_set_state(node, sdk_state(node) != 0 ? 0 : 1);
    return 1;
}
