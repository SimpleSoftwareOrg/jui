#include "parts.h"

SdkSize form_option_measure(SdkNode node, SdkSize max) {
    SdkSize label = sdk_text_size(node, form_select_option_label, sdk_style_body, 0);
    uint32_t padding = sdk_token(sdk_token_control_padding) * form_halves;
    return sdk_size(form_fill(max, sdk_width(label) + padding), sdk_token(sdk_token_control_height));
}

void form_option_paint(SdkNode node, SdkPoint point, SdkSize size) {
    bool chosen = form_chosen(node);
    uint32_t box = chosen ? sdk_box_selection : sdk_box_button_borderless;
    uint32_t top = form_centered(sdk_height(size), sdk_token(sdk_token_line_height_body));
    sdk_rect(point, size, box | form_states(node) << sdk_variant_shift);
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, size, sdk_box_focus_ring);
    }
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t inner = sdk_width(size) > padding * form_halves ? sdk_width(size) - padding * form_halves : 0;
    SdkPoint text = sdk_point(sdk_left(point) + padding, sdk_top(point) + top);
    sdk_text_draw_width(node, form_select_option_label, text, sdk_style_body | sdk_text_one_line | inner << sdk_text_width_shift);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_option, form_select_option_label);
    sdk_a11y_state(node, sdk_a11y_has_selected | (chosen ? sdk_a11y_selected : 0), sdk_slot_count);
}

static uint32_t index_of(SdkNode select, SdkNode option) {
    uint32_t index = 0;
    while (index < sdk_child_count(select) && sdk_child(select, index) != option) {
        index++;
    }
    return index;
}

enum {
    list_page_step = 5
};

bool form_list_key(uint32_t key) {
    bool page = key == sdk_key_page_up || key == sdk_key_page_down;
    return page || key == sdk_key_up || key == sdk_key_down || key == sdk_key_home || key == sdk_key_end;
}

uint32_t form_list_target(uint32_t index, uint32_t last, uint32_t key) {
    switch (key) {
    case sdk_key_up: return index > 0 ? index - 1 : 0;
    case sdk_key_down: return form_less(index + 1, last);
    case sdk_key_page_up: return index > list_page_step ? index - list_page_step : 0;
    case sdk_key_page_down: return form_less(index + list_page_step, last);
    case sdk_key_home: return 0;
    default: return last;
    }
}

static uint32_t moved(SdkNode node, uint32_t key) {
    SdkNode select = sdk_parent(node);
    if (key == sdk_key_escape) {
        if (sdk_kind(select) == form_auto_complete) {
            return 0;
        }
        sdk_history_quiet(select);
        sdk_write_flag(select, form_select_open, 0);
        sdk_focus_move(select);
        return 1;
    }
    if (!form_list_key(key)) {
        return 0;
    }
    sdk_focus_move(sdk_child(select, form_list_target(index_of(select, node), sdk_child_count(select) - 1, key)));
    return 1;
}

static uint32_t typed(SdkNode node, uint32_t kind, uint32_t argument) {
    SdkNode parent = sdk_parent(node);
    if (sdk_kind(parent) == form_select) {
        return kind == sdk_event_text ? form_select_letter(parent, index_of(parent, node) + 1, argument) : 0;
    }
    if (sdk_kind(parent) != form_auto_complete) {
        return 0;
    }
    if (kind == sdk_event_text) {
        return form_suggest_type(parent, sdk_edit_insert, argument);
    }
    return kind == sdk_event_key && argument == sdk_key_backspace ? form_suggest_type(parent, sdk_edit_erase_back, 0) : 0;
}

uint32_t form_option_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_key && moved(node, argument) != 0) {
        return 1;
    }
    if (typed(node, kind, argument) != 0) {
        return 1;
    }
    if (!form_activates(kind, argument)) {
        return form_held(kind);
    }
    if (sdk_kind(sdk_parent(node)) == form_auto_complete) {
        form_suggest_take(node, kind == sdk_event_key && argument == sdk_key_space);
    } else {
        form_choose(node);
    }
    return 1;
}
