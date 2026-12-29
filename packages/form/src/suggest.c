#include "parts.h"

enum {
    hash_mask = 0x3FFFFFFF,
    drop_space = 0x40000000
};

static bool take_drop(SdkNode node) {
    uint32_t state = sdk_state(node);
    if ((state & drop_space) == 0) {
        return false;
    }
    sdk_set_state(node, state & hash_mask);
    return true;
}

static bool hidden(SdkNode node) {
    uint32_t mark = sdk_mark(node);
    return mark != 0 && mark == sdk_text_hash(node, form_auto_complete_value);
}

static bool openable(SdkNode node) {
    bool within = sdk_focused(node) != 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        within = within || sdk_focused(sdk_child(node, i)) != 0;
    }
    return within && sdk_writes(node, form_auto_complete_value) != 0 && sdk_text_length(node, form_auto_complete_value) > 0 && sdk_child_count(node) > 0;
}

static bool showing(SdkNode node) {
    return openable(node) && !hidden(node);
}

void form_suggest_constrain(SdkNode node, SdkSize max) {
    if (max != 0 && showing(node)) {
        sdk_overlay_children(node, sdk_overlay_anchored);
    }
}

SdkSize form_suggest_measure(SdkNode node, SdkSize max) {
    return form_field_measure(node, form_auto_complete_label, max);
}

static void place_suggestions(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        uint32_t height = sdk_height(sdk_child_size(option));
        sdk_place(option, sdk_point(sdk_left(point), top), sdk_size(width, height));
        top += height;
    }
    sdk_overlay_box(node, point, sdk_size(width, top - sdk_top(point)), sdk_box_popup);
}

static void expose(SdkNode node) {
    sdk_a11y(node, sdk_role_combobox, form_auto_complete_label);
    sdk_a11y_state(node, sdk_a11y_has_expanded | (showing(node) ? sdk_a11y_expanded : 0), form_auto_complete_value);
    if (sdk_text_length(node, form_auto_complete_value) == 0) {
        sdk_a11y_description(node, form_auto_complete_placeholder);
    }
}

void form_suggest_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t field = form_field_height(node, form_auto_complete_label);
    SdkPoint text = form_field_box(node, form_auto_complete_label, point, sdk_size(sdk_width(size), field));
    uint32_t length = sdk_text_length(node, form_auto_complete_value);
    uint32_t slot = length > 0 ? form_auto_complete_value : form_auto_complete_placeholder;
    sdk_text_editor(node, form_auto_complete_value, 0);
    sdk_text_draw(node, slot, text, (length > 0 ? sdk_style_body : sdk_style_placeholder) | sdk_text_one_line);
    if (sdk_focused(node) != 0) {
        form_editor_caret(node, form_auto_complete_value, text, form_auto_complete_value);
    } else {
        (void)take_drop(node);
    }
    if (showing(node)) {
        place_suggestions(node, sdk_point(sdk_left(point), sdk_top(point) + field), sdk_width(size));
    } else {
        form_hide_from(node, 0);
    }
    expose(node);
}

void form_suggest_take(SdkNode option, bool by_space) {
    SdkNode field = sdk_parent(option);
    if (sdk_text_length(option, form_select_option_value) == 0) {
        return;
    }
    sdk_scratch_clear();
    form_scratch_text(option, form_select_option_value);
    sdk_write_text(field, form_auto_complete_value, sdk_ref_scratch);
    sdk_set_state(field, (sdk_text_hash(option, form_select_option_value) & hash_mask) | (by_space ? drop_space : 0));
    (void)sdk_action(field, form_auto_complete_action);
    sdk_focus_move(field);
    uint32_t caret = sdk_text_edit(field, form_auto_complete_value, sdk_edit_caret_to, sdk_text_length(option, form_select_option_value));
    (void)caret;
}

uint32_t form_suggest_type(SdkNode field, uint32_t edit, uint32_t argument) {
    if (sdk_writes(field, form_auto_complete_value) == 0) {
        return 0;
    }
    sdk_focus_move(field);
    uint32_t end = sdk_text_length(field, form_auto_complete_value);
    uint32_t caret = sdk_text_edit(field, form_auto_complete_value, sdk_edit_caret_to, end);
    (void)caret;
    return sdk_text_edit(field, form_auto_complete_value, edit, argument) != sdk_node_none ? 1 : 0;
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    if (key == sdk_key_escape && showing(node)) {
        sdk_set_mark(node, sdk_text_hash(node, form_auto_complete_value));
        return 1;
    }
    if ((key != sdk_key_down && key != sdk_key_up) || !openable(node)) {
        return 0;
    }
    if (hidden(node)) {
        sdk_set_mark(node, 0);
        return 1;
    }
    sdk_focus_move(sdk_child(node, key == sdk_key_up ? sdk_child_count(node) - 1 : 0));
    return 1;
}

static uint32_t changed(SdkNode node) {
    if (sdk_mark(node) != 0) {
        sdk_set_mark(node, 0);
    }
    if (sdk_composing(node) != 0) {
        return 1;
    }
    uint32_t hash = sdk_text_hash(node, form_auto_complete_value) & hash_mask;
    if (hash != sdk_state(node) && sdk_text_length(node, form_auto_complete_value) > 0) {
        sdk_set_state(node, hash);
        (void)sdk_action(node, form_auto_complete_action);
    }
    return 1;
}

static uint32_t pressed(SdkNode node, SdkPoint where) {
    uint32_t place = form_editor_hit(node, form_auto_complete_value, where);
    uint32_t caret = sdk_text_edit(node, form_auto_complete_value, sdk_edit_caret_to, place);
    (void)caret;
    return 1;
}

static bool drops_space(SdkNode node, uint32_t kind, uint32_t argument) {
    bool user = kind == sdk_event_change || kind == sdk_event_text || kind == sdk_event_key || kind == sdk_event_press;
    return user && take_drop(node) && kind == sdk_event_text && argument == ' ';
}

uint32_t form_suggest_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (drops_space(node, kind, argument)) {
        return 1;
    }
    switch (kind) {
    case sdk_event_change: return changed(node);
    case sdk_event_text: return sdk_text_edit(node, form_auto_complete_value, sdk_edit_insert, argument) != sdk_node_none ? 1 : 0;
    case sdk_event_key: return keyed(node, argument);
    case sdk_event_press: return pressed(node, argument);
    default: return 0;
    }
}
