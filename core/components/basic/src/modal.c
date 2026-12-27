#include "parts.h"

enum {
    modal_trigger = 0,
    modal_dialog = 1,
    dialog_width = 480,
    dialog_touch = 44,
    dialog_close = 1,
    icon_close = 9,
    component_shift = 32
};

bool basic_is_dialog(SdkNode node) {
    SdkNode parent = sdk_parent(node);
    return parent != sdk_node_none && (sdk_identity(parent) ^ sdk_identity(node)) >> component_shift == 0;
}

__attribute__((minsize)) bool basic_in_dialog(SdkNode node) {
    SdkNode parent = sdk_parent(node);
    return parent != sdk_node_none && basic_is_dialog(parent);
}

static bool modal_open(SdkNode node) {
    return sdk_state(node) != 0 && sdk_child_count(node) > modal_dialog;
}

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t smaller(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static uint32_t less(uint32_t from, uint32_t taken) {
    return from > taken ? from - taken : 0;
}

static uint32_t strip(uint32_t pad) {
    return larger(sdk_token(sdk_token_control_height), pad);
}

static uint32_t inset(SdkNode child, uint32_t pad) {
    return sdk_kind(child) == jui_basic_card ? 0 : pad;
}

static uint32_t width_in(SdkSize max, uint32_t pad) {
    uint32_t margin = pad * basic_halves;
    return less(smaller(sdk_width(max), dialog_width + margin), margin);
}

static void dialog_constrain(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) == 0) {
        return;
    }
    SdkNode child = sdk_child(node, 0);
    uint32_t pad = sdk_token(sdk_token_card_padding);
    uint32_t gap = inset(child, pad);
    uint32_t above = strip(pad) - pad + gap;
    uint32_t taken = above + gap + pad * basic_halves;
    sdk_constrain(child, sdk_size(less(width_in(max, pad), gap * basic_halves), less(sdk_height(max), taken)));
}

void basic_modal_constrain(SdkNode node, SdkSize max) {
    if (basic_is_dialog(node)) {
        dialog_constrain(node, max);
        return;
    }
    uint32_t count = sdk_child_count(node);
    if (count > modal_trigger) {
        sdk_constrain(sdk_child(node, modal_trigger), max);
    }
    if (count <= modal_dialog) {
        return;
    }
    SdkNode dialog = sdk_child(node, modal_dialog);
    if (!modal_open(node) || max == 0) {
        sdk_hide(dialog);
        return;
    }
    sdk_overlay(dialog, sdk_overlay_modal);
    sdk_focus_scope(dialog, 1);
}

SdkSize basic_modal_measure(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) == 0) {
        return 0;
    }
    SdkNode child = sdk_child(node, 0);
    SdkSize first = sdk_child_size(child);
    if (!basic_is_dialog(node)) {
        return first;
    }
    uint32_t pad = sdk_token(sdk_token_card_padding);
    uint32_t gap = inset(child, pad);
    return sdk_size(width_in(max, pad), strip(pad) - pad + gap + sdk_height(first) + gap);
}

static void paint_states(SdkPoint point, SdkSize size, uint32_t states) {
    if (states != 0) {
        sdk_rect(point, size, sdk_box_button_borderless | states << sdk_variant_shift);
    }
}

static void paint_close(SdkNode node, SdkPoint corner, uint32_t top_strip) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t ground = icon + sdk_token(sdk_token_gap);
    uint32_t edge = basic_centered(top_strip, ground);
    SdkPoint point = sdk_point(sdk_left(corner) - edge - ground, sdk_top(corner) + edge);
    paint_states(point, sdk_size(ground, ground), basic_states(node));
    uint32_t within = basic_centered(ground, icon);
    sdk_icon(sdk_point(sdk_left(point) + within, sdk_top(point) + within), sdk_size(icon, icon), icon_close, sdk_style_body);
}

static void offer_close(SdkNode node, SdkPoint corner, uint32_t top_strip) {
    uint32_t side = larger(dialog_touch, top_strip);
    SdkPoint point = sdk_point(less(sdk_left(corner), side), sdk_top(corner));
    sdk_focus(node, point, sdk_size(side, side));
    sdk_hover_takes(node, 1);
    uint32_t entry = sdk_a11y_row(node, dialog_close, 0, sdk_role_button);
    sdk_a11y_row_box(entry, point, sdk_size(side, side));
    sdk_scratch_clear();
    basic_put_text("Close");
    sdk_a11y_row_text(entry, sdk_ref_scratch);
    sdk_a11y_row_state(entry, sdk_focused(node) != 0 ? sdk_a11y_active : 0);
}

static void dialog_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkNode child = sdk_child(node, 0);
    SdkSize first = sdk_child_size(child);
    uint32_t pad = sdk_token(sdk_token_card_padding);
    uint32_t top_strip = strip(pad);
    uint32_t gap = inset(child, pad);
    uint32_t above = top_strip - pad + gap;
    SdkSize card = sdk_size(width_in(size, pad), above + sdk_height(first) + gap);
    uint32_t left = sdk_left(point) + basic_centered(sdk_width(size), sdk_width(card));
    uint32_t top = sdk_top(point) + basic_centered(sdk_height(size), sdk_height(card));
    sdk_rect(sdk_point(left, top), card, sdk_box_card);
    sdk_overlay_box(sdk_parent(node), sdk_point(left, top), card, sdk_box_card);
    SdkPoint corner = sdk_point(left + sdk_width(card), top);
    paint_close(node, corner, top_strip);
    sdk_a11y(node, sdk_role_dialog, sdk_slot_count);
    offer_close(node, corner, top_strip);
    sdk_place(child, sdk_point(left + gap, top + above), sdk_size(less(sdk_width(card), gap * basic_halves), sdk_height(first)));
}

static void trigger_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkNode trigger = sdk_child(node, modal_trigger);
    sdk_focus(node, point, size);
    if (sdk_kind(trigger) != jui_basic_button) {
        paint_states(point, size, basic_states(node) & ~(uint32_t)sdk_variant_pressed);
    }
    sdk_place(trigger, point, size);
    sdk_a11y(node, sdk_role_button, sdk_slot_count);
    sdk_a11y_state(node, sdk_a11y_has_expanded | (modal_open(node) ? sdk_a11y_expanded : 0), sdk_slot_count);
}

__attribute__((minsize)) void basic_modal_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_child_count(node) == 0) {
        return;
    }
    if (basic_is_dialog(node)) {
        dialog_paint(node, point, size);
    } else {
        trigger_paint(node, point, size);
    }
}

static bool activates(uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    return key || (kind == sdk_event_release && argument != 0);
}

static uint32_t dialog_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (sdk_focused(node) == 0 || (kind != sdk_event_press && !activates(kind, argument))) {
        return 0;
    }
    if (kind != sdk_event_press) {
        sdk_set_state(sdk_parent(node), 0);
    }
    return 1;
}

uint32_t basic_modal_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (basic_is_dialog(node)) {
        return dialog_event(node, kind, argument);
    }
    bool closing = kind == sdk_event_dismiss || (kind == sdk_event_key && argument == sdk_key_escape);
    if (modal_open(node)) {
        sdk_set_state(node, closing ? 0 : 1);
        return closing ? 1 : 0;
    }
    if (kind == sdk_event_press) {
        return 1;
    }
    sdk_set_state(node, activates(kind, argument) ? 1 : 0);
    return modal_open(node) ? 1 : 0;
}
