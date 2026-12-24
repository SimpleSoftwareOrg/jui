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
    return parent != sdk_node_none && sdk_kind(node) == jui_basic_modal && sdk_kind(parent) == jui_basic_modal &&
           sdk_identity(parent) >> component_shift == sdk_identity(node) >> component_shift;
}

bool basic_in_dialog(SdkNode node) {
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

static uint32_t around(void) {
    return sdk_token(sdk_token_card_padding);
}

static uint32_t strip(void) {
    return larger(sdk_token(sdk_token_control_height), around());
}

static uint32_t inset(SdkNode node) {
    return sdk_kind(sdk_child(node, 0)) == jui_basic_card ? 0 : around();
}

static uint32_t above(SdkNode node) {
    return strip() - around() + inset(node);
}

static uint32_t width_in(SdkSize max) {
    return less(smaller(sdk_width(max), dialog_width + around() * basic_halves), around() * basic_halves);
}

static void dialog_constrain(SdkNode node, SdkSize max) {
    uint32_t taken = above(node) + inset(node) + around() * basic_halves;
    if (sdk_child_count(node) > 0) {
        sdk_constrain(sdk_child(node, 0), sdk_size(less(width_in(max), inset(node) * basic_halves), less(sdk_height(max), taken)));
    }
}

void basic_modal_constrain(SdkNode node, SdkSize max) {
    if (basic_is_dialog(node)) {
        dialog_constrain(node, max);
        return;
    }
    if (sdk_child_count(node) > modal_trigger) {
        sdk_constrain(sdk_child(node, modal_trigger), max);
    }
    if (sdk_child_count(node) <= modal_dialog) {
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
    SdkSize first = sdk_child_size(sdk_child(node, 0));
    return basic_is_dialog(node) ? sdk_size(width_in(max), above(node) + sdk_height(first) + inset(node)) : first;
}

static void paint_close(SdkNode node, SdkPoint corner) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t ground = icon + sdk_token(sdk_token_gap);
    uint32_t edge = basic_centered(strip(), ground);
    uint32_t states = basic_states(node);
    SdkPoint point = sdk_point(sdk_left(corner) - edge - ground, sdk_top(corner) + edge);
    if (states != 0) {
        sdk_rect(point, sdk_size(ground, ground), sdk_box_button_borderless | states << sdk_variant_shift);
    }
    uint32_t within = basic_centered(ground, icon);
    sdk_icon(sdk_point(sdk_left(point) + within, sdk_top(point) + within), sdk_size(icon, icon), icon_close, sdk_style_body);
}

static void offer_close(SdkNode node, SdkPoint corner) {
    uint32_t side = larger(dialog_touch, strip());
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
    SdkSize card = basic_modal_measure(node, size);
    uint32_t left = sdk_left(point) + basic_centered(sdk_width(size), sdk_width(card));
    uint32_t top = sdk_top(point) + basic_centered(sdk_height(size), sdk_height(card));
    sdk_rect(sdk_point(left, top), card, sdk_box_card);
    sdk_overlay_box(sdk_parent(node), sdk_point(left, top), card, sdk_box_card);
    SdkPoint corner = sdk_point(left + sdk_width(card), top);
    paint_close(node, corner);
    sdk_a11y(node, sdk_role_dialog, sdk_slot_count);
    offer_close(node, corner);
    SdkSize inner = sdk_size(less(sdk_width(card), inset(node) * basic_halves), sdk_height(sdk_child_size(sdk_child(node, 0))));
    sdk_place(sdk_child(node, 0), sdk_point(left + inset(node), top + above(node)), inner);
}

static void trigger_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkNode trigger = sdk_child(node, modal_trigger);
    bool open = modal_open(node);
    bool button = sdk_kind(trigger) == jui_basic_button;
    if (!open && !button) {
        sdk_focus(node, point, size);
    }
    if (!open && !button && sdk_hovered(node) != 0) {
        sdk_rect(point, size, sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift);
    }
    sdk_place(trigger, point, size);
    sdk_a11y(node, sdk_role_button, sdk_slot_count);
    sdk_a11y_state(node, sdk_a11y_has_expanded | (open ? sdk_a11y_expanded : 0), sdk_slot_count);
}

void basic_modal_paint(SdkNode node, SdkPoint point, SdkSize size) {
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
