#include <string.h>

#include "parts.h"
#include "packages/shared/shared.h"

enum {
    mark_word_bytes = 8,
    warning_bytes = 7,
    error_bytes = 5
};

typedef struct {
    SdkPoint sign;
    SdkPoint label;
    SdkPoint badge;
    SdkSize pill;
    SdkSize text;
    uint32_t state;
    uint32_t icon;
    uint32_t gap;
    uint32_t mark;
    uint32_t side;
    uint32_t label_width;
    bool badged;
    bool icon_only;
} ItemPlan;

static bool is_row(uint32_t state) {
    return (state & nav_item_row) != 0;
}

static bool is_current(uint32_t state) {
    return (state & nav_item_current) != 0;
}

uint32_t nav_item_words(uint32_t state) {
    if (is_current(state)) {
        return is_row(state) ? sdk_style_chosen : sdk_style_chosen_caption | ((state & nav_item_bar) != 0 ? sdk_text_strong : 0);
    }
    return is_row(state) ? sdk_style_body : sdk_style_caption;
}

SdkSize nav_item_measure(SdkNode node, SdkSize max) {
    uint32_t state = sdk_state(node);
    uint32_t icon = nav_icon_side();
    uint32_t beside = icon + sdk_token(sdk_token_gap);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    SdkSize label = sdk_text_size(node, nav_nav_item_label, nav_item_words(state), 0);
    bool row = is_row(state);
    (void)max;
    uint32_t width = row ? beside + sdk_width(label) : nav_more(icon, sdk_width(label));
    uint32_t pad = (state & nav_item_dense) != 0 ? 0 : padding + padding;
    uint32_t height = row ? nav_more(icon, sdk_height(label)) + pad : beside + sdk_token(sdk_token_line_height_caption) + padding;
    return sdk_size(width + padding + padding, nav_more(height, sdk_token(sdk_token_control_height)));
}

static uint32_t ground_of(SdkNode node, uint32_t state) {
    uint32_t variant = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    variant |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    variant |= sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0;
    uint32_t row = is_current(state) ? sdk_box_mark : sdk_box_item;
    return (is_row(state) ? row : sdk_box_button_borderless) | variant << sdk_variant_shift;
}

static void place_row(ItemPlan *plan, SdkPoint point, SdkSize size, SdkSize label) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t left = sdk_left(point) + padding;
    uint32_t right = sdk_left(point) + nav_minus(sdk_width(size), padding + sdk_width(plan->pill));
    plan->sign = sdk_point(left, sdk_top(point) + nav_centered(sdk_height(size), plan->icon));
    plan->label = sdk_point(left + plan->icon + plan->gap, sdk_top(point) + nav_centered(sdk_height(size), sdk_height(label)));
    plan->badge = sdk_point(right, sdk_top(point) + nav_centered(sdk_height(size), sdk_height(plan->pill)));
}

uint32_t nav_item_words_top(SdkPoint point, SdkSize size) {
    uint32_t above = nav_icon_side() + sdk_token(sdk_token_gap);
    return sdk_top(point) + nav_centered(sdk_height(size), above + sdk_token(sdk_token_line_height_caption)) + above;
}

static uint32_t icon_and_marks(const ItemPlan *plan) {
    if (plan->badged && plan->mark != 1) {
        return plan->icon / nav_halves + sdk_width(plan->pill) + (plan->mark != 0 ? plan->side : 0);
    }
    return plan->icon + (plan->badged ? sdk_width(plan->text) : (plan->mark != 0 ? plan->side : 0));
}

static uint32_t icon_left(const ItemPlan *plan, uint32_t width) {
    uint32_t centered = nav_centered(width, plan->icon);
    return (plan->state & nav_item_bar) != 0 ? nav_less(centered, nav_minus(width, icon_and_marks(plan))) : centered;
}

static void place_stacked(ItemPlan *plan, SdkPoint point, SdkSize size, SdkSize label) {
    uint32_t half = plan->icon / nav_halves;
    uint32_t inset = (plan->state & nav_item_bar) != 0 ? plan->gap / nav_halves : 0;
    uint32_t left = sdk_left(point) + icon_left(plan, sdk_width(size));
    uint32_t words = nav_item_words_top(point, size);
    uint32_t top = nav_minus(words, plan->icon + plan->gap);
    uint32_t label_left = sdk_left(point) + nav_more(nav_centered(sdk_width(size), sdk_width(label)), inset);
    plan->sign = sdk_point(left, top + plan->gap / nav_halves);
    plan->label = sdk_point(label_left, words);
    plan->badge = sdk_point(left + half, nav_more(nav_minus(top + plan->gap / nav_halves + half, sdk_height(plan->pill)), sdk_top(point)));
}

static void paint_ring(const ItemPlan *plan, SdkPoint point, SdkSize size) {
    uint32_t free = plan->icon_only ? plan->gap * nav_halves : 0;
    uint32_t width = nav_less(plan->icon * nav_halves + plan->gap, nav_minus(sdk_width(size), free));
    uint32_t centered = sdk_left(point) + nav_centered(sdk_width(size), width);
    uint32_t left = nav_less(centered, sdk_left(plan->sign));
    SdkPoint start = sdk_point(left, sdk_top(plan->sign) - plan->gap / nav_halves);
    sdk_rect(start, sdk_size(centered + width - left, plan->icon + plan->gap), sdk_box_mark_sign);
}

static void paint_sign(SdkNode node, const ItemPlan *plan) {
    int32_t sign = shared_icon_of(sdk_number(node, nav_nav_item_icon));
    if (sign != shared_icon_none) {
        uint32_t style = is_current(plan->state) ? sdk_style_chosen : sdk_style_body;
        sdk_icon(plan->sign, sdk_size(plan->icon, plan->icon), (uint32_t)sign, style);
    }
}

static uint32_t mark_number(int32_t number) {
    if (number == nav_nav_item_mark_warning || number == nav_nav_item_mark_error) {
        return (uint32_t)number - 1;
    }
    return 0;
}

static uint32_t mark_of(SdkNode node) {
    int32_t number = sdk_number(node, nav_nav_item_mark);
    if (number != 0) {
        return mark_number(number);
    }
    uint8_t word[mark_word_bytes];
    SdkTextSpan span = {word, mark_word_bytes, 0};
    uint32_t length = sdk_text_copy(node, nav_nav_item_mark, &span);
    if (length == warning_bytes && memcmp(word, "warning", warning_bytes) == 0) {
        return 1;
    }
    return length == error_bytes && memcmp(word, "error", error_bytes) == 0 ? nav_halves : 0;
}

static void describe_mark(SdkNode node, bool badged, uint32_t mark) {
    if (badged) {
        (void)nav_put_slot(node, nav_nav_item_badge, 0);
        (void)sdk_scratch_put(',');
        (void)sdk_scratch_put(' ');
    } else {
        sdk_scratch_clear();
    }
    nav_put_text(nav_texts[mark == 1 ? nav_text_needs_you : nav_text_trouble]);
    sdk_a11y_description(node, sdk_ref_scratch);
}

static void draw_badge(SdkNode node, SdkPoint start, uint32_t tone) {
    sdk_text_draw_width(node, nav_nav_item_badge, start, sdk_style_badge | tone << sdk_text_tone_shift | sdk_text_one_line | sdk_text_uncut);
}

static SdkPoint mark_spot(const ItemPlan *plan, uint32_t side, SdkPoint point, SdkSize size) {
    uint32_t half = plan->gap / nav_halves;
    uint32_t right = sdk_left(plan->badge) + sdk_width(plan->pill);
    bool warn_count = plan->badged && plan->mark == 1;
    if (is_row(plan->state)) {
        uint32_t drop = warn_count ? sdk_width(plan->text) : (plan->badged ? sdk_width(plan->pill) + half : 0) + side;
        return sdk_point(nav_minus(right, drop), sdk_top(point) + nav_centered(sdk_height(size), warn_count ? sdk_height(plan->text) : side));
    }
    uint32_t left = plan->badged && plan->mark != 1 ? right : sdk_left(plan->sign) + plan->icon;
    if ((plan->state & nav_item_bar) != 0) {
        left = nav_less(left, sdk_left(point) + nav_minus(sdk_width(size), warn_count ? sdk_width(plan->text) : side));
    }
    return sdk_point(left, nav_more(nav_minus(sdk_top(plan->sign), half), sdk_top(point)));
}

static void paint_mark_at(SdkNode node, const ItemPlan *plan, SdkPoint point, SdkSize size) {
    bool warning = plan->mark == 1;
    SdkPoint spot = mark_spot(plan, plan->side, point, size);
    if (plan->badged && warning) {
        draw_badge(node, spot, sdk_tone_warning);
    } else if (plan->mark != 0) {
        uint32_t tone = warning ? sdk_tone_warning : sdk_tone_error;
        sdk_icon(spot, sdk_size(plan->side, plan->side), warning ? nav_icon_warning : nav_icon_error, tone << sdk_text_tone_shift);
    }
}

static void paint_mark(SdkNode node, const ItemPlan *plan, SdkPoint point, SdkSize size) {
    if (plan->badged && plan->mark != 1) {
        uint32_t left = sdk_left(plan->badge) + nav_centered(sdk_width(plan->pill), sdk_width(plan->text));
        uint32_t top = nav_minus(sdk_top(plan->badge), (sdk_height(plan->text) - sdk_height(plan->pill)) / nav_halves);
        sdk_rect(plan->badge, plan->pill, sdk_box_button_primary | sdk_variant_error << sdk_variant_shift);
        draw_badge(node, sdk_point(left, top), sdk_tone_on_error);
    }
    paint_mark_at(node, plan, point, size);
    if (plan->mark != 0) {
        describe_mark(node, plan->badged, plan->mark);
    } else if (plan->badged) {
        sdk_a11y_description(node, nav_nav_item_badge);
    }
}

static void prepare_item(SdkNode node, ItemPlan *plan, SdkPoint point, SdkSize size) {
    plan->state = sdk_state(node);
    plan->icon = nav_icon_side();
    plan->icon_only = (plan->state & nav_item_icon_only) != 0;
    plan->gap = sdk_token(sdk_token_gap);
    plan->mark = mark_of(node);
    plan->side = is_row(plan->state) ? plan->icon : nav_more((plan->icon + plan->gap) / nav_halves, sdk_token(sdk_token_font_size_body));
    plan->badged = sdk_text_length(node, nav_nav_item_badge) != 0;
    plan->text = plan->badged ? sdk_text_size(node, nav_nav_item_badge, sdk_style_badge, 0) : 0;
    uint32_t height = sdk_token(sdk_token_font_size_caption) + plan->gap / nav_halves;
    plan->pill = sdk_size(nav_more(sdk_width(plan->text) + plan->gap, height), height);
    SdkSize label = plan->icon_only ? 0 : sdk_text_size(node, nav_nav_item_label, nav_item_words(plan->state), 0);
    plan->label_width = sdk_width(label);
    if (is_row(plan->state)) {
        place_row(plan, point, size, label);
    } else {
        place_stacked(plan, point, size, label);
    }
}

static uint32_t row_label_room(const ItemPlan *plan, SdkPoint point, SdkSize size) {
    uint32_t edge = sdk_left(point) + sdk_width(size);
    if (plan->mark != 0) {
        edge = nav_minus(sdk_left(mark_spot(plan, plan->icon, point, size)), plan->gap);
    }
    if (plan->badged && plan->mark != 1) {
        edge = nav_less(edge, nav_minus(sdk_left(plan->badge), plan->gap));
    }
    uint32_t room = nav_minus(edge, sdk_left(plan->label));
    bool trailing = plan->badged || plan->mark != 0;
    return trailing && room > 0 && plan->label_width <= room + plan->gap / nav_halves ? nav_more(room, plan->label_width) : room;
}

static void paint_label(SdkNode node, const ItemPlan *plan, SdkPoint point, SdkSize size) {
    if (plan->icon_only) {
        return;
    }
    uint32_t inset = (plan->state & nav_item_bar) != 0 ? plan->gap / nav_halves : 0;
    uint32_t stacked = nav_minus(sdk_left(point) + nav_minus(sdk_width(size), inset), sdk_left(plan->label));
    uint32_t room = is_row(plan->state) ? row_label_room(plan, point, size) : stacked;
    sdk_text_draw_width(node, nav_nav_item_label, plan->label, nav_item_words(plan->state) | sdk_text_one_line | room << sdk_text_width_shift);
}

void nav_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    ItemPlan plan;
    prepare_item(node, &plan, point, size);
    uint32_t ground = plan.icon_only ? nav_minus(sdk_top(plan.label), sdk_top(point)) : sdk_height(size);
    sdk_rect(point, sdk_size(sdk_width(size), ground), ground_of(node, plan.state));
    if (!is_row(plan.state) && is_current(plan.state) && sdk_number(node, nav_nav_item_icon) > 0) {
        paint_ring(&plan, point, size);
    }
    paint_sign(node, &plan);
    paint_label(node, &plan, point, size);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_link, nav_nav_item_label);
    sdk_a11y_state(node, is_current(plan.state) ? sdk_a11y_current : 0, sdk_slot_count);
    paint_mark(node, &plan, point, size);
}

static void close_modal_drawer(SdkNode node) {
    SdkNode drawer = sdk_parent(node);
    bool modal = drawer != sdk_node_none && sdk_kind(drawer) == nav_drawer && sdk_number(drawer, nav_drawer_variant) == nav_drawer_variant_modal;
    if (modal) {
        sdk_history_quiet(drawer);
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
