#include "packages/shared/shared.h"
#include "parts.h"

static bool open_now(SdkNode node) {
    return sdk_number(node, form_select_open) != 0;
}

static bool multiple(SdkNode node) {
    return sdk_number(node, form_select_mode) == form_select_mode_multiple;
}

bool form_chosen(SdkNode option) {
    SdkNode parent = sdk_parent(option);
    return sdk_kind(parent) == form_select && sdk_list_has(option, parent, form_select_value, form_select_option_value) != 0;
}

static void close_list(SdkNode node) {
    sdk_history_quiet(node);
    sdk_write_flag(node, form_select_open, 0);
    sdk_set_state(node, 0);
}

static void flip_entry(SdkNode item, SdkNode select, uint32_t source, bool *joined) {
    if (*joined) {
        sdk_history_join(select);
    }
    sdk_list_flip(item, select, form_select_value, source);
    *joined = true;
}

static bool same_entry(SdkNode option, SdkNode select, uint32_t index) {
    uint32_t entry = sdk_option(form_select_value, index, sdk_option_value);
    for (uint32_t pos = 0;; pos++) {
        uint32_t left = sdk_text_byte(select, entry, pos);
        if (left != sdk_text_byte(option, form_select_option_value, pos)) {
            return false;
        }
        if (left == sdk_byte_end) {
            return true;
        }
    }
}

static void pick_one(SdkNode option, SdkNode select) {
    bool joined = false;
    if (!form_chosen(option)) {
        flip_entry(option, select, form_select_option_value, &joined);
        if (!form_chosen(option)) {
            return;
        }
    }
    for (uint32_t left = sdk_list_count(select, form_select_value); left > 0; left--) {
        if (!same_entry(option, select, left - 1)) {
            flip_entry(select, select, sdk_option(form_select_value, left - 1, sdk_option_value), &joined);
        }
    }
    if (sdk_list_count(select, form_select_value) != 1) {
        sdk_list_pick(option, select, form_select_value, form_select_option_value);
    }
}

void form_choose(SdkNode option) {
    SdkNode select = sdk_parent(option);
    if (multiple(select)) {
        sdk_list_flip(option, select, form_select_value, form_select_option_value);
        return;
    }
    pick_one(option, select);
    close_list(select);
    sdk_focus_move(select);
}

static bool focus_within(SdkNode node) {
    bool within = sdk_focused(node) != 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        within = within || sdk_focused(sdk_child(node, i)) != 0;
    }
    return within;
}

static bool stays_open(SdkNode node) {
    bool within = focus_within(node);
    if (open_now(node) && !within && sdk_state(node) != 0) {
        close_list(node);
        return open_now(node);
    }
    if (sdk_state(node) != (within ? 1u : 0u) && open_now(node)) {
        sdk_set_state(node, within ? 1 : 0);
    }
    return open_now(node);
}

void form_select_constrain(SdkNode node, SdkSize max) {
    if (open_now(node) && max != 0 && sdk_child_count(node) > 0) {
        sdk_overlay_children(node, sdk_overlay_anchored);
    }
}

SdkSize form_select_measure(SdkNode node, SdkSize max) {
    return form_field_measure(node, form_select_label, max);
}

static uint32_t entered(SdkNode node, uint32_t plain) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (form_chosen(sdk_child(node, i))) {
            return i;
        }
    }
    return plain;
}

static void place_list(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        uint32_t height = sdk_height(sdk_child_size(option));
        sdk_place(option, sdk_point(sdk_left(point), top), sdk_size(width, height));
        top += height;
    }
    sdk_overlay_shows(sdk_child(node, entered(node, 0)));
    sdk_overlay_box(node, point, sdk_size(width, top - sdk_top(point)), sdk_box_popup);
}

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t limit;
    uint32_t shown;
    uint32_t hidden;
    uint32_t total;
    bool overflow;
} Tags;

static uint32_t tag_width(SdkNode option) {
    uint32_t text = sdk_width(sdk_text_size(option, form_select_option_label, sdk_style_body, 0));
    return text + sdk_token(sdk_token_control_padding) * form_halves;
}

static void put_more(uint32_t hidden) {
    sdk_scratch_clear();
    (void)sdk_scratch_put('+');
    form_entry_put_decimal(hidden);
}

static uint32_t more_width(SdkNode node, uint32_t hidden) {
    put_more(hidden);
    return sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_caption, 0));
}

static void paint_tag(SdkNode option, Tags *tags, uint32_t span) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t inner = span > padding * form_halves ? span - padding * form_halves : 0;
    sdk_rect(sdk_point(tags->left, tags->top - gap / form_tag_quarter), sdk_size(span, line + gap / form_halves), sdk_box_button);
    uint32_t style = sdk_style_body | sdk_text_one_line | inner << sdk_text_width_shift;
    sdk_text_draw_width(option, form_select_option_label, sdk_point(tags->left + padding, tags->top), style);
    tags->left += span + gap;
}

static void paint_more(SdkNode node, Tags *tags, uint32_t hidden) {
    put_more(hidden);
    uint32_t edge = tags->limit + sdk_token(sdk_token_control_padding);
    uint32_t room = edge > tags->left ? edge - tags->left : 0;
    uint32_t style = sdk_style_caption | sdk_text_one_line | room << sdk_text_width_shift;
    sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(tags->left, tags->top), style);
}

static bool draw_plain(SdkNode node, SdkPoint text, uint32_t limit) {
    uint32_t inner = limit > sdk_left(text) ? limit - sdk_left(text) : 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        if (form_chosen(option)) {
            sdk_text_draw_width(option, form_select_option_label, text, sdk_style_body | sdk_text_one_line | inner << sdk_text_width_shift);
            return true;
        }
    }
    return false;
}

static uint32_t tag_room(SdkNode node, const Tags *tags) {
    uint32_t limit = tags->limit;
    uint32_t after = tags->total - tags->shown - 1;
    if (tags->overflow && after > 0) {
        uint32_t edge = limit + sdk_token(sdk_token_control_padding);
        uint32_t need = sdk_token(sdk_token_gap) + more_width(node, after);
        limit = form_less(limit, edge > need ? edge - need : 0);
    }
    return limit > tags->left ? limit - tags->left : 0;
}

static void place_tag(SdkNode node, SdkNode option, Tags *tags) {
    if (tags->hidden > 0) {
        tags->hidden++;
        return;
    }
    uint32_t room = tag_room(node, tags);
    uint32_t width = tag_width(option);
    uint32_t span = form_less(width, room);
    if ((width <= room || tags->shown == 0) && span > 0) {
        paint_tag(option, tags, span);
        tags->shown++;
    } else {
        tags->hidden++;
    }
}

static uint32_t chosen_count(SdkNode node, uint32_t *total_width) {
    uint32_t count = 0;
    uint32_t gap = sdk_token(sdk_token_gap);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        if (form_chosen(option)) {
            *total_width += (count > 0 ? gap : 0) + tag_width(option);
            count++;
        }
    }
    return count;
}

static bool draw_chosen(SdkNode node, SdkPoint text, uint32_t limit) {
    if (!multiple(node)) {
        return draw_plain(node, text, limit);
    }
    uint32_t total_width = 0;
    uint32_t total = chosen_count(node, &total_width);
    uint32_t room = limit > sdk_left(text) ? limit - sdk_left(text) : 0;
    Tags tags = {sdk_left(text), sdk_top(text), limit, 0, 0, total, total_width > room};
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        if (form_chosen(option)) {
            place_tag(node, option, &tags);
        }
    }
    if (tags.hidden > 0) {
        paint_more(node, &tags, tags.hidden);
    }
    return total > 0;
}

void form_scratch_text(SdkNode node, uint32_t slot) {
    for (uint32_t i = 0;; i++) {
        uint32_t byte = sdk_text_byte(node, slot, i);
        if (byte == sdk_byte_end || sdk_scratch_put(byte) == 0) {
            return;
        }
    }
}

static bool speak_chosen(SdkNode node) {
    bool any = false;
    sdk_scratch_clear();
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode option = sdk_child(node, i);
        if (form_chosen(option)) {
            if (any) {
                form_entry_put_comma();
            }
            form_scratch_text(option, form_select_option_label);
            any = true;
        }
    }
    return any;
}

static void expose(SdkNode node, bool open) {
    uint32_t flags = sdk_a11y_has_expanded | (open ? sdk_a11y_expanded : 0);
    sdk_a11y(node, sdk_role_combobox, form_select_label);
    if (speak_chosen(node)) {
        sdk_a11y_state(node, flags, sdk_ref_scratch);
        return;
    }
    sdk_a11y_state(node, flags, sdk_slot_count);
    sdk_a11y_description(node, form_select_placeholder);
}

static void paint_arrow(SdkPoint point, SdkSize size, uint32_t field) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t control = sdk_token(sdk_token_control_height);
    uint32_t right = sdk_left(point) + sdk_width(size) - form_less(sdk_width(size), icon + sdk_token(sdk_token_control_padding));
    SdkPoint corner = sdk_point(right, sdk_top(point) + field - control + form_centered(control, icon));
    sdk_icon(corner, sdk_size(icon, icon), form_icon_down, sdk_style_body);
}

enum {
    prefix_max = 24,
    prefix_shift = 5,
    prefix_mask = 0x1F,
    word_rest_ms = 1000,
    word_ended = 1,
    word_base = 2
};

static void word_tick(SdkNode node) {
    uint32_t anchor = sdk_anchor(node);
    if (sdk_mark(node) == 0 || anchor == word_ended) {
        return;
    }
    uint32_t now = sdk_now_ms() + word_base;
    if (anchor == 0) {
        sdk_set_anchor(node, now < word_base ? word_base : now);
        sdk_wake_after(node, word_rest_ms);
        return;
    }
    uint32_t elapsed = now - anchor;
    if (elapsed >= word_rest_ms) {
        sdk_set_anchor(node, word_ended);
    } else {
        sdk_wake_after(node, word_rest_ms - elapsed);
    }
}

static void close_marks(SdkNode node) {
    form_hide_from(node, 0);
    sdk_set_mark(node, 0);
    sdk_set_anchor(node, 0);
}

void form_select_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t field = form_field_height(node, form_select_label);
    SdkPoint text = form_field_box(node, form_select_label, point, sdk_size(sdk_width(size), field));
    uint32_t reserve = sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_control_padding) * form_halves;
    uint32_t limit = sdk_left(point) + sdk_width(size) - form_less(sdk_width(size), reserve);
    if (!draw_chosen(node, text, limit)) {
        uint32_t inner = limit > sdk_left(text) ? limit - sdk_left(text) : 0;
        sdk_text_draw_width(node, form_select_placeholder, text, sdk_style_placeholder | sdk_text_one_line | inner << sdk_text_width_shift);
    }
    paint_arrow(point, size, field);
    bool open = stays_open(node);
    if (open) {
        place_list(node, sdk_point(sdk_left(point), sdk_top(point) + field), sdk_width(size));
        word_tick(node);
    } else {
        close_marks(node);
    }
    expose(node, open);
}

static bool starts_with(SdkNode option, const uint8_t *want, uint32_t length) {
    uint8_t head[prefix_max];
    SdkTextSpan span = {head, length, 0};
    if (sdk_text_copy(option, form_select_option_label, &span) < length) {
        return false;
    }
    sdk_text_fold(option, &span);
    for (uint32_t i = 0; i < length; i++) {
        if (head[i] != want[i]) {
            return false;
        }
    }
    return true;
}

static uint32_t find_option(SdkNode select, uint32_t start, const uint8_t *want, uint32_t length) {
    uint32_t count = sdk_child_count(select);
    for (uint32_t step = 0; step < count; step++) {
        uint32_t index = (start + step) % count;
        SdkNode option = sdk_child(select, index);
        if (starts_with(option, want, length)) {
            sdk_focus_move(option);
            sdk_set_mark(select, (index << prefix_shift) | length);
            sdk_set_anchor(select, 0);
            return 1;
        }
    }
    return 0;
}

static uint32_t held_prefix(SdkNode select, uint8_t *want, uint32_t added, uint32_t *from) {
    uint32_t mark = sdk_mark(select);
    uint32_t kept = mark & prefix_mask;
    *from = mark >> prefix_shift;
    if (sdk_anchor(select) == word_ended || kept == 0 || *from >= sdk_child_count(select) || kept + added > prefix_max) {
        return 0;
    }
    SdkNode option = sdk_child(select, *from);
    SdkTextSpan span = {want, kept, 0};
    if (sdk_focused(option) == 0 || sdk_text_copy(option, form_select_option_label, &span) < kept) {
        return 0;
    }
    sdk_text_fold(select, &span);
    return kept;
}

uint32_t form_select_letter(SdkNode select, uint32_t start, uint32_t letter) {
    uint8_t want[prefix_max];
    uint8_t next[shared_letter_bytes];
    uint32_t length = open_now(select) && sdk_child_count(select) > 0 ? shared_letter_fold(select, letter, next) : 0;
    if (length == 0) {
        return 0;
    }
    uint32_t from = 0;
    uint32_t kept = held_prefix(select, want, length, &from);
    for (uint32_t i = 0; i < length; i++) {
        want[kept + i] = next[i];
    }
    if (kept > 0 && find_option(select, from, want, kept + length) != 0) {
        return 1;
    }
    return find_option(select, start, next, length);
}

static bool to_edge(uint32_t key) {
    return key == sdk_key_home || key == sdk_key_end;
}

static bool walks(SdkNode node, uint32_t key) {
    return key == sdk_key_down || key == sdk_key_up || (to_edge(key) && open_now(node));
}

static uint32_t enter_list(SdkNode node, uint32_t key) {
    uint32_t count = sdk_child_count(node);
    if (!open_now(node)) {
        sdk_history_quiet(node);
        sdk_write_flag(node, form_select_open, 1);
        return 1;
    }
    uint32_t plain = key == sdk_key_up || key == sdk_key_end ? count - 1 : 0;
    if (count > 0) {
        sdk_focus_move(sdk_child(node, to_edge(key) ? plain : entered(node, plain)));
    }
    return 1;
}

static uint32_t letter_from_field(SdkNode node, uint32_t letter) {
    uint32_t count = open_now(node) ? sdk_child_count(node) : 0;
    return count > 0 ? form_select_letter(node, entered(node, count - 1) + 1, letter) : 0;
}

uint32_t form_select_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool key = kind == sdk_event_key;
    if (kind == sdk_event_dismiss || (key && argument == sdk_key_escape && open_now(node))) {
        close_list(node);
        return 1;
    }
    if (kind == sdk_event_text) {
        return letter_from_field(node, argument);
    }
    if (key && walks(node, argument)) {
        return enter_list(node, argument);
    }
    if (!form_activates(kind, argument)) {
        return form_held(kind);
    }
    sdk_history_quiet(node);
    sdk_write_flag(node, form_select_open, open_now(node) ? 0 : 1);
    return 1;
}
