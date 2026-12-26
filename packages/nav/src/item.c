#include "parts.h"

static bool in_row(SdkNode node) {
    return (sdk_state(node) & nav_item_row) != 0;
}

static bool is_dense(SdkNode node) {
    return (sdk_state(node) & nav_item_dense) != 0;
}

static bool selected(SdkNode node) {
    return (sdk_state(node) & nav_item_current) != 0;
}

static uint32_t words_of(SdkNode node) {
    if (selected(node)) {
        return in_row(node) ? sdk_style_chosen : sdk_style_chosen_caption;
    }
    return in_row(node) ? sdk_style_body : sdk_style_caption;
}

static SdkSize label_size(SdkNode node) {
    return sdk_text_size(node, nav_nav_item_label, words_of(node), 0);
}

SdkSize nav_item_measure(SdkNode node, SdkSize max) {
    uint32_t icon = nav_icon_side();
    uint32_t beside = icon + sdk_token(sdk_token_gap);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    SdkSize label = label_size(node);
    bool row = in_row(node);
    (void)max;
    uint32_t width = row ? beside + sdk_width(label) : nav_more(icon, sdk_width(label));
    uint32_t pad = is_dense(node) ? 0 : padding + padding;
    uint32_t height = row ? nav_more(icon, sdk_height(label)) + pad : beside + sdk_height(label) + padding;
    return sdk_size(width + padding + padding, nav_more(height, sdk_token(sdk_token_control_height)));
}

static uint32_t ground_of(SdkNode node) {
    uint32_t state = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    state |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    state |= sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0;
    uint32_t row = selected(node) ? sdk_box_mark : sdk_box_item;
    return (in_row(node) ? row : sdk_box_button_borderless) | state << sdk_variant_shift;
}

typedef struct {
    SdkPoint sign;
    SdkPoint label;
    SdkPoint badge;
    SdkSize pill;
} ItemPlan;

static SdkSize badge_size(SdkNode node) {
    SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_badge, 0);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t height = sdk_token(sdk_token_font_size_caption) + gap / nav_halves;
    return sdk_size(nav_more(sdk_width(text) + gap, height), height);
}

static void place_row(ItemPlan *plan, SdkPoint point, SdkSize size, SdkSize label) {
    uint32_t icon = nav_icon_side();
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t left = sdk_left(point) + padding;
    uint32_t right = sdk_left(point) + nav_minus(sdk_width(size), padding + sdk_width(plan->pill));
    plan->sign = sdk_point(left, sdk_top(point) + nav_centered(sdk_height(size), icon));
    plan->label = sdk_point(left + icon + sdk_token(sdk_token_gap), sdk_top(point) + nav_centered(sdk_height(size), sdk_height(label)));
    plan->badge = sdk_point(right, sdk_top(point) + nav_centered(sdk_height(size), sdk_height(plan->pill)));
}

static void place_stacked(ItemPlan *plan, SdkPoint point, SdkSize size, SdkSize label) {
    uint32_t icon = nav_icon_side();
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t half = icon / nav_halves;
    uint32_t left = sdk_left(point) + nav_centered(sdk_width(size), icon);
    uint32_t top = sdk_top(point) + nav_centered(sdk_height(size), icon + gap + sdk_height(label));
    plan->sign = sdk_point(left, top + gap / nav_halves);
    plan->label = sdk_point(sdk_left(point) + nav_centered(sdk_width(size), sdk_width(label)), top + icon + gap);
    plan->badge = sdk_point(left + half, nav_more(top + gap / nav_halves + half - sdk_height(plan->pill), sdk_top(point)));
}

static void paint_ring(SdkPoint sign, SdkPoint point, SdkSize size) {
    uint32_t icon = nav_icon_side();
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t width = nav_less(icon * nav_halves + gap, sdk_width(size));
    uint32_t left = sdk_left(point) + nav_centered(sdk_width(size), width);
    sdk_rect(sdk_point(left, sdk_top(sign) - gap / nav_halves), sdk_size(width, icon + gap), sdk_box_mark_sign);
}

static void paint_sign(SdkNode node, SdkPoint corner) {
    uint32_t side = nav_icon_side();
    int32_t icon = sdk_number(node, nav_nav_item_icon);
    if (icon > 0) {
        uint32_t style = selected(node) ? sdk_style_chosen : sdk_style_body;
        sdk_icon(corner, sdk_size(side, side), icon <= nav_icon_count ? (uint32_t)icon - 1 : 0, style);
    }
}

static bool matches_word(SdkNode node, uint32_t slot, const char *word) {
    uint32_t i = 0;
    while (word[i] != 0) {
        if (sdk_text_byte(node, slot, i) != (uint8_t)word[i]) {
            return false;
        }
        i++;
    }
    return sdk_text_byte(node, slot, i) == sdk_byte_end;
}

static uint32_t mark_of(SdkNode node) {
    int32_t number = sdk_number(node, nav_nav_item_mark);
    if (number == nav_nav_item_mark_warning || number == nav_nav_item_mark_error) {
        return (uint32_t)number;
    }
    if (number != 0) {
        return nav_nav_item_mark_none;
    }
    if (matches_word(node, nav_nav_item_mark, nav_texts[nav_text_warning])) {
        return nav_nav_item_mark_warning;
    }
    return matches_word(node, nav_nav_item_mark, nav_texts[nav_text_error]) ? nav_nav_item_mark_error : nav_nav_item_mark_none;
}

static void put_word(const char *word) {
    for (uint32_t i = 0; word[i] != 0; i++) {
        (void)sdk_scratch_put((uint8_t)word[i]);
    }
}

static void describe_mark(SdkNode node, bool has_badge, const char *word) {
    sdk_scratch_clear();
    if (has_badge) {
        uint32_t length = 0;
        for (uint32_t byte = sdk_text_byte(node, nav_nav_item_badge, 0); byte != sdk_byte_end; byte = sdk_text_byte(node, nav_nav_item_badge, length)) {
            length++;
            (void)sdk_scratch_put(byte);
        }
        put_word(", ");
    }
    put_word(word);
    sdk_a11y_description(node, sdk_ref_scratch);
}

static uint32_t mark_side(bool row) {
    uint32_t icon = nav_icon_side();
    return row ? icon : icon / nav_halves + sdk_token(sdk_token_gap) / nav_halves;
}

static uint32_t stacked_top(const ItemPlan *plan, SdkPoint point) {
    return nav_more(nav_minus(sdk_top(plan->sign), sdk_token(sdk_token_gap) / nav_halves), sdk_top(point));
}

static uint32_t mark_left(SdkNode node, const ItemPlan *plan, uint32_t side) {
    bool has_badge = sdk_text_length(node, nav_nav_item_badge) != 0;
    if (in_row(node)) {
        uint32_t shift = has_badge ? sdk_width(plan->pill) + sdk_token(sdk_token_gap) / nav_halves : 0;
        return sdk_left(plan->badge) + sdk_width(plan->pill) - shift - side;
    }
    return has_badge ? sdk_left(plan->badge) + sdk_width(plan->pill) : sdk_left(plan->sign) + nav_icon_side();
}

static void paint_warning_count(SdkNode node, const ItemPlan *plan, SdkPoint point, SdkSize size) {
    SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_badge, 0);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t left = in_row(node) ? sdk_left(point) + nav_minus(sdk_width(size), padding + sdk_width(text))
                                 : sdk_left(plan->sign) + nav_icon_side();
    uint32_t top = in_row(node) ? sdk_top(point) + nav_centered(sdk_height(size), sdk_height(text))
                                : stacked_top(plan, point);
    uint32_t style = sdk_style_badge | sdk_tone_warning << sdk_text_tone_shift;
    sdk_text_draw_width(node, nav_nav_item_badge, sdk_point(left, top), style | sdk_text_one_line | sdk_text_uncut);
}

static void paint_pill(SdkNode node, SdkPoint corner, SdkSize pill) {
    SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_badge, 0);
    uint32_t above = (sdk_height(text) - sdk_height(pill)) / nav_halves;
    sdk_rect(corner, pill, sdk_box_button_primary | sdk_variant_error << sdk_variant_shift);
    SdkPoint start = sdk_point(sdk_left(corner) + nav_centered(sdk_width(pill), sdk_width(text)), nav_minus(sdk_top(corner), above));
    uint32_t style = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift;
    sdk_text_draw_width(node, nav_nav_item_badge, start, style | sdk_text_one_line | sdk_text_uncut);
}

static void say_mark(SdkNode node, uint32_t mark, bool has_badge) {
    if (mark == nav_nav_item_mark_warning) {
        describe_mark(node, has_badge, nav_texts[nav_text_needs_you]);
    } else if (mark == nav_nav_item_mark_error) {
        describe_mark(node, has_badge, nav_texts[nav_text_trouble]);
    } else if (has_badge) {
        sdk_a11y_description(node, nav_nav_item_badge);
    }
}

static void paint_mark_sign(SdkNode node, const ItemPlan *plan, uint32_t mark, SdkPoint point, SdkSize size) {
    uint32_t side = mark_side(in_row(node));
    uint32_t icon = mark == nav_nav_item_mark_warning ? nav_icon_warning : nav_icon_error;
    uint32_t tone = mark == nav_nav_item_mark_warning ? sdk_tone_warning : sdk_tone_error;
    uint32_t top = in_row(node) ? sdk_top(point) + nav_centered(sdk_height(size), side) : stacked_top(plan, point);
    sdk_icon(sdk_point(mark_left(node, plan, side), top), sdk_size(side, side), icon, sdk_style_body | tone << sdk_text_tone_shift);
}

static void paint_mark(SdkNode node, const ItemPlan *plan, SdkPoint point, SdkSize size) {
    uint32_t mark = mark_of(node);
    bool has_badge = sdk_text_length(node, nav_nav_item_badge) != 0;
    if (has_badge && mark != nav_nav_item_mark_warning) {
        paint_pill(node, plan->badge, plan->pill);
    }
    if (has_badge && mark == nav_nav_item_mark_warning) {
        paint_warning_count(node, plan, point, size);
    } else if (mark == nav_nav_item_mark_warning || mark == nav_nav_item_mark_error) {
        paint_mark_sign(node, plan, mark, point, size);
    }
    say_mark(node, mark, has_badge);
}

static uint32_t label_limit(SdkNode node, const ItemPlan *plan, SdkPoint point, SdkSize size) {
    uint32_t edge = sdk_left(point) + sdk_width(size);
    uint32_t mark = mark_of(node);
    bool has_badge = sdk_text_length(node, nav_nav_item_badge) != 0;
    if (!in_row(node) || (!has_badge && mark == nav_nav_item_mark_none)) {
        return edge;
    }
    if (has_badge && mark == nav_nav_item_mark_warning) {
        SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_badge, 0);
        return edge - nav_less(sdk_token(sdk_token_control_padding) + sdk_width(text), sdk_width(size));
    }
    if (mark == nav_nav_item_mark_warning || mark == nav_nav_item_mark_error) {
        return mark_left(node, plan, mark_side(true));
    }
    return sdk_left(plan->badge);
}

void nav_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    ItemPlan plan;
    plan.pill = badge_size(node);
    sdk_rect(point, size, ground_of(node));
    if (in_row(node)) {
        place_row(&plan, point, size, label_size(node));
    } else {
        place_stacked(&plan, point, size, label_size(node));
        if (selected(node)) {
            paint_ring(plan.sign, point, size);
        }
    }
    paint_sign(node, plan.sign);
    uint32_t room = nav_minus(label_limit(node, &plan, point, size), sdk_left(plan.label));
    sdk_text_draw_width(node, nav_nav_item_label, plan.label, words_of(node) | sdk_text_one_line | room << sdk_text_width_shift);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_link, nav_nav_item_label);
    sdk_a11y_state(node, selected(node) ? sdk_a11y_current : 0, sdk_slot_count);
    paint_mark(node, &plan, point, size);
}

static void close_modal_drawer(SdkNode node) {
    SdkNode drawer = sdk_parent(node);
    bool modal = drawer != sdk_node_none && sdk_kind(drawer) == nav_drawer && sdk_number(drawer, nav_drawer_variant) == nav_drawer_variant_modal;
    if (modal) {
        sdk_write_flag(drawer, nav_drawer_open, 0);
    }
}

uint32_t nav_item_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool activate = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    if (kind == sdk_event_press) {
        return 1;
    }
    if (kind == sdk_event_release) {
        activate = argument != 0;
    }
    if (activate) {
        nav_go(node);
        (void)sdk_action(node, nav_nav_item_action);
        close_modal_drawer(node);
    }
    return activate ? 1 : 0;
}
