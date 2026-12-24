#include "parts.h"

enum {
    part_card = 0,
    part_action = 1,
    part_close = 2
};

typedef struct {
    SdkPoint point;
    SdkSize size;
} Area;

static const char close_name[] = "Close";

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

static bool offered(SdkNode node, uint32_t part) {
    return part == part_close ? closable(node) : part == part_action && sdk_text_length(node, overlay_toast_action_label) > 0;
}

static uint32_t active_part(SdkNode node) {
    uint32_t chosen = sdk_anchor(node);
    if (offered(node, chosen)) {
        return chosen;
    }
    return offered(node, part_action) ? part_action : (closable(node) ? part_close : part_card);
}

static uint32_t close_left(SdkNode node, uint32_t width) {
    uint32_t mark = sdk_token(sdk_token_card_padding) + sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap) / overlay_halves;
    uint32_t taken = overlay_more(mark, sdk_token(sdk_token_control_height));
    return closable(node) && width > taken ? width - taken : width;
}

static uint32_t label_left(SdkNode node, uint32_t width) {
    uint32_t taken = close_room(node) + sdk_token(sdk_token_card_padding) + sdk_width(sdk_text_size(node, overlay_toast_action_label, sdk_style_link, 0));
    return width > taken ? width - taken : 0;
}

static Area area_of(SdkNode node, uint32_t part, SdkSize card) {
    uint32_t middle = close_left(node, sdk_width(card));
    uint32_t half = sdk_token(sdk_token_gap) / overlay_halves;
    uint32_t label = label_left(node, sdk_width(card));
    uint32_t least = middle > sdk_token(sdk_token_control_height) ? middle - sdk_token(sdk_token_control_height) : 0;
    uint32_t start = overlay_less(label > half ? label - half : 0, least);
    uint32_t left = part == part_close ? middle : start;
    uint32_t right = part == part_close ? sdk_width(card) : middle;
    Area area = {sdk_point(left, 0), sdk_size(right - left, sdk_height(card))};
    return area;
}

static uint32_t part_at(SdkNode node, SdkPoint where) {
    SdkSize card = sdk_child_size(node);
    for (uint32_t part = part_action; part <= part_close; part++) {
        Area area = area_of(node, part, card);
        uint32_t left = sdk_left(area.point);
        if (offered(node, part) && sdk_left(where) >= left && sdk_left(where) - left < sdk_width(area.size)) {
            return part;
        }
    }
    return part_card;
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

static uint32_t states_of(SdkNode node, uint32_t part) {
    SdkPoint pointer = sdk_hover_point(node);
    uint32_t states = pointer != sdk_hover_none && part_at(node, pointer) == part ? sdk_variant_hover : 0;
    states |= sdk_pressed(node) != 0 && sdk_anchor(node) == part ? sdk_variant_pressed : 0;
    return states | (sdk_focus_visible(node) != 0 && active_part(node) == part ? sdk_variant_focused : 0);
}

static void paint_part(SdkNode node, uint32_t part, SdkPoint point, SdkSize size) {
    uint32_t around = sdk_token(sdk_token_gap) / (part == part_close ? overlay_halves * overlay_halves : overlay_halves);
    uint32_t states = states_of(node, part);
    if (states != 0) {
        SdkPoint corner = sdk_point(sdk_left(point) - around, sdk_top(point) - around);
        sdk_rect(corner, sdk_size(sdk_width(size) + around * overlay_halves, sdk_height(size) + around * overlay_halves),
                 sdk_box_button_borderless | states << sdk_variant_shift);
    }
    if (part == part_close) {
        sdk_icon(point, size, overlay_icon_close, sdk_style_body);
    } else {
        sdk_text_draw_width(node, overlay_toast_action_label, point, sdk_style_link | sdk_text_one_line | sdk_text_uncut);
    }
}

static void paint_parts(SdkNode node, SdkPoint point, SdkSize card) {
    SdkPoint pointer = sdk_hover_point(node);
    sdk_hover_takes(node, pointer != sdk_hover_none && part_at(node, pointer) != part_card ? 1 : 0);
    uint32_t top = sdk_top(point) + sdk_token(sdk_token_card_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    if (offered(node, part_action)) {
        SdkSize label = sdk_text_size(node, overlay_toast_action_label, sdk_style_link, 0);
        paint_part(node, part_action, sdk_point(sdk_left(point) + label_left(node, sdk_width(card)), top), label);
    }
    if (closable(node)) {
        uint32_t right = sdk_left(point) + sdk_width(card) - sdk_token(sdk_token_card_padding);
        paint_part(node, part_close, sdk_point(right - icon, top), sdk_size(icon, icon));
    }
    if (active_part(node) == part_card && sdk_focus_visible(node) != 0) {
        sdk_rect(point, card, sdk_box_focus_ring);
    }
}

static void expose_part(SdkNode node, uint32_t part, SdkPoint point, SdkSize card) {
    if (!offered(node, part)) {
        return;
    }
    Area area = area_of(node, part, card);
    uint32_t entry = sdk_a11y_row(node, part, 0, sdk_role_button);
    sdk_a11y_row_box(entry, sdk_point(sdk_left(point) + sdk_left(area.point), sdk_top(point)), area.size);
    sdk_scratch_clear();
    for (uint32_t i = 0; i < sizeof close_name - 1; i++) {
        (void)sdk_scratch_put((uint8_t)close_name[i]);
    }
    sdk_a11y_row_text(entry, part == part_close ? sdk_ref_scratch : overlay_toast_action_label);
    sdk_a11y_row_state(entry, sdk_focused(node) != 0 && active_part(node) == part ? sdk_a11y_active : 0);
}

static void expose_toast(SdkNode node, SdkPoint point, SdkSize card) {
    sdk_a11y(node, urgent(node) ? sdk_role_alert : sdk_role_status, overlay_toast_message);
    if (offered(node, part_action)) {
        sdk_a11y_description(node, overlay_toast_action_label);
    }
    sdk_a11y_state(node, urgent(node) ? sdk_a11y_live_assertive : sdk_a11y_live_polite, sdk_slot_count);
    expose_part(node, part_action, point, card);
    expose_part(node, part_close, point, card);
}

static void toast_card(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    sdk_place(node, point, size);
    sdk_rect(point, size, sdk_box_card);
    SdkPoint content = sdk_point(sdk_left(point) + padding, sdk_top(point) + padding);
    sdk_icon(content, sdk_size(icon, icon), toast_icon(node), urgent(node) ? sdk_style_error : sdk_style_body);
    SdkPoint text = sdk_point(sdk_left(content) + icon + sdk_token(sdk_token_gap), sdk_top(content));
    sdk_text_draw_width(node, overlay_toast_message, text, sdk_style_body | toast_message_width(node, sdk_width(size)) << sdk_text_width_shift);
    paint_parts(node, point, size);
    sdk_focus(node, point, size);
    expose_toast(node, point, size);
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
        if (sdk_mark(node) != 0) {
            sdk_set_mark(node, 0);
        }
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

static uint32_t close_toast(SdkNode node) {
    sdk_write_flag(node, overlay_toast_open, 0);
    sdk_set_anchor(node, part_card);
    return 1;
}

static uint32_t ran(SdkNode node, uint32_t part) {
    if (part == part_card) {
        return 0;
    }
    if (part == part_action) {
        (void)sdk_action(node, overlay_toast_action);
    }
    return close_toast(node);
}

static uint32_t toast_key(SdkNode node, uint32_t key) {
    switch (key) {
    case sdk_key_enter:
    case sdk_key_space: return ran(node, active_part(node));
    case sdk_key_escape: return sdk_focused(node) != 0 ? close_toast(node) : 0;
    case sdk_key_left:
    case sdk_key_right:
        sdk_set_anchor(node, key == sdk_key_left ? part_action : part_close);
        return 1;
    default: return 0;
    }
}

uint32_t overlay_toast_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_part: return part_at(node, argument);
    case sdk_event_press: sdk_set_anchor(node, part_at(node, argument)); return 1;
    case sdk_event_release: return argument != 0 ? ran(node, sdk_anchor(node)) : 0;
    case sdk_event_key: return toast_key(node, argument);
    case sdk_event_dismiss: return close_toast(node);
    default: return 0;
    }
}
