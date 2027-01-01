#include "parts.h"

enum {
    tabs_width = 320,
    underline_parts = 16,
    modal_trigger = 0,
    modal_content = 1,
    place_bits = 8,
    place_mask = 0xFF,
    component_shift = 32,
    bare_title = 1 << 16,
    word_factor = 31
};

uint32_t basic_tab_title(uint32_t slot, uint32_t index) {
    return sdk_option(slot, index, sdk_option_title);
}

static uint32_t tab_count(SdkNode node) {
    uint32_t titles = sdk_option_count(node, jui_basic_tabs_tabs);
    return titles > sdk_child_count(node) ? titles : sdk_child_count(node);
}

static uint32_t tab_part(SdkNode node, uint32_t index) {
    if (index >= sdk_child_count(node)) {
        return bare_title + index;
    }
    uint32_t component = sdk_identity(sdk_child(node, index)) >> component_shift & UINT32_MAX;
    return component + 1;
}

static uint32_t tab_of(SdkNode node, uint32_t part) {
    uint32_t index = 0;
    while (index < tab_count(node) && tab_part(node, index) != part) {
        index++;
    }
    return index;
}

static uint32_t selected_tab(SdkNode node) {
    uint32_t count = tab_count(node);
    uint32_t found = tab_of(node, sdk_state(node) >> place_bits);
    uint32_t place = sdk_state(node) & place_mask;
    return found < count ? found : place < count ? place : 0;
}

static void show_tab(SdkNode node, uint32_t index) {
    if (index < tab_count(node)) {
        sdk_set_state(node, tab_part(node, index) << place_bits | (index & place_mask));
    }
}

static uint32_t select_tab(SdkNode node, uint32_t index) {
    show_tab(node, index);
    return 1;
}

void basic_tabs_constrain(SdkNode node, SdkSize max) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t height = sdk_height(max) < sdk_pack_mask && sdk_height(max) > bar ? sdk_height(max) - bar : sdk_height(max);
    uint32_t selected = selected_tab(node);
    show_tab(node, selected);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (i == selected) {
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
    uint32_t pressed = sdk_pressed(node) != 0 ? tab_of(node, sdk_pressed_part()) : count;
    uint32_t index = pressed < count ? pressed : hovered;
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

static SdkNode shown_child(SdkNode part) {
    uint32_t index = 0;
    while (index + 1 < sdk_child_count(part) && sdk_child_size(sdk_child(part, index)) == 0) {
        index++;
    }
    return sdk_child(part, index);
}

static bool gives_place(SdkNode part) {
    uint32_t kind = sdk_kind(part);
    return sdk_child_count(part) > 0 && (kind == jui_basic_card || kind == jui_basic_tabs || kind >= jui_basic_kind_count);
}

static bool fills_room(SdkNode part) {
    while (gives_place(part)) {
        part = shown_child(part);
    }
    bool fills = false;
    for (uint32_t i = 0; sdk_kind(part) == jui_basic_column && i < sdk_child_count(part); i++) {
        fills = fills || sdk_number(sdk_child(part, i), sdk_slot_weight) > 0;
    }
    return fills;
}

static uint32_t panel_height(SdkNode panel, uint32_t room) {
    uint32_t natural = sdk_height(sdk_child_size(panel));
    return natural < room && !fills_room(panel) ? natural : room;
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
        uint32_t room = sdk_height(size) > bar ? sdk_height(size) - bar : 0;
        sdk_place(panel, sdk_point(sdk_left(point), sdk_top(point) + bar), sdk_size(sdk_width(size), panel_height(panel, room)));
    }
    paint_bar(node, point, width, count);
    sdk_focus(node, point, sdk_size(sdk_width(size), bar));
    sdk_a11y(node, sdk_role_tablist, sdk_slot_count);
}

static uint32_t arrow_key(SdkNode node, uint32_t key) {
    if (sdk_focused(node) == 0) {
        return 0;
    }
    uint32_t count = tab_count(node);
    uint32_t selected = selected_tab(node);
    switch (key) {
    case sdk_key_left: return select_tab(node, selected > 0 ? selected - 1 : 0);
    case sdk_key_right: return select_tab(node, selected + 1 < count ? selected + 1 : selected);
    case sdk_key_home: return select_tab(node, 0);
    case sdk_key_end: return select_tab(node, count > 0 ? count - 1 : 0);
    default: return 0;
    }
}

static uint32_t word_of(SdkNode node) {
    uint32_t word = 1;
    for (uint32_t i = 0; i < tab_count(node); i++) {
        word = word * word_factor + tab_part(node, i);
    }
    return word;
}

uint32_t basic_tabs_event(SdkNode node, uint32_t kind, uint32_t argument) {
    uint32_t count = tab_count(node);
    switch (kind) {
    case sdk_event_part: return count > 0 ? tab_part(node, tab_at(argument, sdk_width(sdk_child_size(node)) / count, count)) : 0;
    case sdk_event_parts: return argument != 0 ? 0 : word_of(node);
    case sdk_event_press: return count > 0 ? 1 : 0;
    case sdk_event_release: return argument != 0 ? select_tab(node, tab_of(node, sdk_pressed_part())) : 1;
    case sdk_event_key: return arrow_key(node, argument);
    default: return 0;
    }
}
