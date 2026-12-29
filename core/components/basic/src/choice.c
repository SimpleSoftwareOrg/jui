#include "parts.h"

enum {
    choice_width = 240,
    cursor_none = 0,
    label_bytes = 256,
    query_bytes = 128,
    query_points = 32,
    query_style = sdk_style_body | sdk_text_one_line
};

static uint8_t label_text[label_bytes];
static uint8_t query_text[query_bytes];
static uint32_t told[sdk_a11y_row_cap];

typedef struct {
    SdkNode node;
    uint32_t width;
    uint32_t pointed;
    uint32_t place;
    uint32_t count;
    bool selected;
} Painting;

static uint32_t cursor_of(SdkNode node) {
    return sdk_state(node);
}

static uint32_t option_part(SdkNode node, uint32_t index) {
    return sdk_text_hash(node, sdk_option(jui_basic_choice_options, index, sdk_option_value)) | 1;
}

static uint32_t option_named(SdkNode node, uint32_t part, uint32_t place) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    for (uint32_t step = 0; step <= count; step++) {
        if (step <= place && place - step < count && option_part(node, place - step) == part) {
            return place - step;
        }
        if (place + step < count && option_part(node, place + step) == part) {
            return place + step;
        }
    }
    return count;
}

static void set_cursor(SdkNode node, uint32_t cursor) {
    sdk_set_state(node, cursor);
    sdk_set_mark(node, cursor == cursor_none ? 0 : option_part(node, cursor - 1));
}

static void follow_options(SdkNode node) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t cursor = cursor_of(node);
    if (cursor == cursor_none || count == 0) {
        return;
    }
    uint32_t index = option_named(node, sdk_mark(node), cursor - 1);
    set_cursor(node, index < count ? index + 1 : cursor < count ? cursor : count);
}

static bool filtering(SdkNode node) {
    return sdk_number(node, jui_basic_choice_filterable) != 0;
}

static bool in_filter(SdkNode node) {
    return filtering(node) && sdk_focused(node) != 0 && cursor_of(node) == cursor_none;
}

static bool chips(SdkNode node) {
    return sdk_number(node, jui_basic_choice_display) == jui_basic_choice_chips;
}

static uint32_t option_label(uint32_t index) {
    return sdk_option(jui_basic_choice_options, index, sdk_option_label);
}

static uint32_t read_small(SdkNode node, uint32_t slot, SdkTextSpan text) {
    uint32_t length = sdk_text_copy(node, slot, &text);
    text.capacity = length < text.capacity ? length : text.capacity;
    sdk_text_fold(node, &text);
    return text.capacity;
}

static uint32_t read_query(SdkNode node) {
    return filtering(node) ? read_small(node, sdk_ref_local, (SdkTextSpan){query_text, query_bytes, 0}) : 0;
}

static bool shown(SdkNode node, uint32_t index, uint32_t query) {
    if (query == 0) {
        return true;
    }
    uint32_t label = read_small(node, option_label(index), (SdkTextSpan){label_text, label_bytes, 0});
    uint32_t same = 0;
    for (uint32_t start = 0; same < query && start + query <= label; start++) {
        same = 0;
        while (same < query && label_text[start + same] == query_text[same]) {
            same++;
        }
    }
    return same == query;
}

static uint32_t filter_height(SdkNode node) {
    return filtering(node) ? sdk_token(sdk_token_control_height) + sdk_token(sdk_token_gap) : 0;
}

static bool many_of(SdkNode node) {
    return sdk_number(node, jui_basic_choice_variant) == jui_basic_choice_multiple;
}

static uint32_t mark_size(SdkNode node) {
    return sdk_token(many_of(node) ? sdk_token_check_size : sdk_token_radio_size);
}

static uint32_t option_width(SdkNode node, uint32_t index, uint32_t width) {
    uint32_t text = sdk_width(sdk_text_size(node, option_label(index), sdk_style_body, 0));
    if (chips(node)) {
        uint32_t chip = text + sdk_token(sdk_token_control_padding) * basic_halves;
        return width > 0 && chip > width ? width : chip;
    }
    return mark_size(node) + sdk_token(sdk_token_gap) + text;
}

static void place_start(SdkNode node, uint32_t width, BasicPlace *place) {
    uint32_t gap = sdk_token(sdk_token_gap);
    *place = (BasicPlace){
        sdk_token(sdk_token_control_height) + gap,
        gap,
        width,
        0,
        sdk_label_space(node) + filter_height(node),
        chips(node),
        false,
        read_query(node),
    };
}

static bool fills(SdkNode node) {
    return filtering(node) || sdk_option_count(node, jui_basic_choice_checks) != 0;
}

static SdkSize grown(SdkSize size, SdkPoint corner, uint32_t span) {
    uint32_t right = sdk_left(corner) + span;
    return sdk_size(right > sdk_width(size) ? right : sdk_width(size), sdk_top(corner) + sdk_token(sdk_token_control_height));
}

static uint32_t hugged(SdkNode node, const BasicPlace *place, uint32_t width) {
    bool rows = place->chips && place->top > sdk_label_space(node) + filter_height(node);
    return rows || width > place->width ? place->width : width;
}

static SdkSize content_size(SdkNode node, uint32_t limit) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    BasicPlace place;
    place_start(node, limit, &place);
    SdkSize size = sdk_size(fills(node) ? limit : sdk_width(sdk_text_size(node, jui_basic_choice_label, sdk_style_caption, 0)), place.top);
    for (uint32_t i = 0; i < count; i++) {
        if (!shown(node, i, place.query)) {
            continue;
        }
        uint32_t span = place.chips || sdk_width(size) < limit ? option_width(node, i, limit) : 0;
        size = grown(size, basic_place_next(&place, place.chips ? span : 0), span);
    }
    return sdk_size(hugged(node, &place, sdk_width(size)), sdk_height(size));
}

static uint32_t message_index(SdkNode node) {
    return basic_failed(node, jui_basic_choice_checks, jui_basic_choice_value);
}

static uint32_t message_slot(uint32_t failed) {
    return sdk_option(jui_basic_choice_checks, failed - 1, sdk_option_message);
}

static uint32_t message_height(SdkNode node, uint32_t width) {
    uint32_t failed = message_index(node);
    return failed != 0 ? basic_note_height(node, message_slot(failed), width) : 0;
}

SdkSize basic_choice_measure(SdkNode node, SdkSize max) {
    basic_mark_disabled(node, jui_basic_choice_disabled);
    SdkSize content = content_size(node, sdk_width(max) < sdk_pack_mask ? sdk_width(max) : choice_width);
    return sdk_size(sdk_width(content), sdk_height(content) + message_height(node, sdk_width(content)));
}

static bool chosen(SdkNode node, uint32_t index) {
    return sdk_list_has(node, node, jui_basic_choice_value, sdk_option(jui_basic_choice_options, index, sdk_option_value)) != 0;
}

static uint32_t starting_cursor(SdkNode node) {
    uint32_t cursor = sdk_option_count(node, jui_basic_choice_options);
    while (cursor > 1 && (many_of(node) || !chosen(node, cursor - 1))) {
        cursor--;
    }
    return cursor;
}

static void place_cursor(SdkNode node) {
    follow_options(node);
    if (cursor_of(node) == cursor_none && !filtering(node) && sdk_focus_visible(node) != 0) {
        set_cursor(node, starting_cursor(node));
    }
}

static bool inside_option(SdkPoint where, SdkPoint corner, uint32_t width, uint32_t height) {
    return sdk_top(where) >= sdk_top(corner) && sdk_top(where) < sdk_top(corner) + height &&
           sdk_left(where) >= sdk_left(corner) && sdk_left(where) < sdk_left(corner) + width;
}

static uint32_t index_at(SdkNode node, SdkPoint where) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t height = sdk_token(sdk_token_control_height);
    BasicPlace place;
    place_start(node, width, &place);
    for (uint32_t i = 0; i < count; i++) {
        if (!shown(node, i, place.query)) {
            continue;
        }
        uint32_t span = place.chips ? option_width(node, i, width) : 0;
        SdkPoint corner = basic_place_next(&place, span);
        if (inside_option(where, corner, place.chips ? span : option_width(node, i, width), height)) {
            return i;
        }
    }
    return count;
}

static bool over_filter(SdkNode node, SdkPoint where) {
    if (!filtering(node) || where == sdk_hover_none) {
        return false;
    }
    uint32_t above = sdk_label_space(node);
    return sdk_top(where) >= above && sdk_top(where) - above < sdk_token(sdk_token_control_height);
}

static uint32_t pointed_option(SdkNode node) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    SdkPoint where = sdk_hover_point(node);
    uint32_t index = where == sdk_hover_none ? count : index_at(node, where);
    sdk_hover_takes(node, index < count ? 1 : over_filter(node, where) ? sdk_hover_text : 0);
    return index < count && sdk_pressed(node) != 0 && option_part(node, index) != sdk_pressed_part() ? count : index;
}

static uint32_t cursor_states(SdkNode node, uint32_t index, uint32_t pointed) {
    uint32_t states = basic_error(node, jui_basic_choice_checks, jui_basic_choice_value) | (index == pointed ? sdk_variant_hover : 0);
    return states | (sdk_focus_visible(node) != 0 && cursor_of(node) == index + 1 ? sdk_variant_focused : 0);
}

static void paint_chip(const Painting *painting, uint32_t index, SdkPoint corner, uint32_t span) {
    SdkNode node = painting->node;
    uint32_t height = sdk_token(sdk_token_control_height);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t kept = painting->selected ? ~(uint32_t)sdk_variant_error : ~0u;
    uint32_t states = cursor_states(node, index, painting->pointed) & kept;
    uint32_t box = (painting->selected ? sdk_box_button_primary : sdk_box_button) | states << sdk_variant_shift;
    sdk_rect(corner, sdk_size(span, height), box);
    uint32_t top = sdk_top(corner) + basic_centered(height, sdk_token(sdk_token_line_height_body));
    SdkPoint text = sdk_point(sdk_left(corner) + padding, top);
    uint32_t inner = span > padding * basic_halves ? span - padding * basic_halves : 0;
    uint32_t style = (painting->selected ? sdk_style_inverse : sdk_style_body) | sdk_text_one_line;
    sdk_text_draw_width(node, option_label(index), text, style | inner << sdk_text_width_shift);
}

static uint32_t mark_box(const Painting *painting) {
    uint32_t chosen_box = many_of(painting->node) ? sdk_box_check_mark : sdk_box_radio_on;
    return painting->selected ? chosen_box : chosen_box == sdk_box_radio_on ? sdk_box_radio_off : sdk_box_check_off;
}

static void paint_check(const Painting *painting, uint32_t index, SdkPoint corner) {
    SdkNode node = painting->node;
    uint32_t mark = mark_size(node);
    uint32_t height = sdk_token(sdk_token_control_height);
    uint32_t box = mark_box(painting) | cursor_states(node, index, painting->pointed) << sdk_variant_shift;
    sdk_rect(sdk_point(sdk_left(corner), sdk_top(corner) + basic_centered(height, mark)), sdk_size(mark, mark), box);
    uint32_t top = sdk_top(corner) + basic_centered(height, sdk_token(sdk_token_line_height_body));
    uint32_t lead = mark + sdk_token(sdk_token_gap);
    uint32_t inner = painting->width > lead ? painting->width - lead : 0;
    uint32_t style = sdk_style_body | sdk_text_one_line | inner << sdk_text_width_shift;
    sdk_text_draw_width(node, option_label(index), sdk_point(sdk_left(corner) + lead, top), style);
}

static void paint_message(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t failed = message_index(node);
    if (failed == 0) {
        return;
    }
    uint32_t lines = message_height(node, sdk_width(size));
    uint32_t top = sdk_height(size) > lines ? sdk_height(size) - lines : 0;
    basic_note_draw(node, message_slot(failed), sdk_point(sdk_left(point), sdk_top(point) + top), sdk_width(size));
}

static void edit_filter(SdkNode node) {
    uint32_t flags = sdk_disabled(node) != 0 ? sdk_editor_disabled : 0;
    flags |= sdk_focused(node) == 0 ? sdk_editor_yields : 0;
    sdk_text_editor(node, sdk_ref_local, flags | query_points << sdk_editor_limit_shift);
}

static void tell_filter(SdkNode node, SdkPoint corner, SdkSize size) {
    uint32_t entry = sdk_a11y_row(node, 0, 0, sdk_role_textbox);
    sdk_a11y_row_box(entry, corner, size);
    sdk_a11y_row_text(entry, jui_basic_choice_label);
    sdk_a11y_row_state(entry, sdk_disabled(node) != 0 ? sdk_a11y_disabled : 0);
}

static void paint_filter(SdkNode node, SdkPoint point, uint32_t width) {
    if (!filtering(node)) {
        return;
    }
    uint32_t height = sdk_token(sdk_token_control_height);
    SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + sdk_label_space(node));
    uint32_t states = over_filter(node, sdk_hover_point(node)) ? sdk_variant_hover : 0;
    states |= in_filter(node) ? sdk_variant_focused : 0;
    sdk_rect(corner, sdk_size(width, height), sdk_box_field | states << sdk_variant_shift);
    tell_filter(node, corner, sdk_size(width, height));
    uint32_t top = sdk_top(corner) + basic_centered(height, sdk_token(sdk_token_line_height_body));
    SdkPoint text = sdk_point(sdk_left(corner) + sdk_token(sdk_token_control_padding), top);
    if (sdk_focused(node) == 0 || in_filter(node)) {
        edit_filter(node);
    }
    sdk_text_draw(node, sdk_ref_local, text, sdk_style_body | sdk_text_one_line);
    if (in_filter(node) && sdk_disabled(node) == 0) {
        basic_editor_caret(basic_editor_marked(node, sdk_ref_local, query_style, text));
    }
}

static uint32_t shown_count(SdkNode node, uint32_t query) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t left = 0;
    for (uint32_t i = 0; i < count && query > 0; i++) {
        left += shown(node, i, query) ? 1 : 0;
    }
    return query > 0 ? left : count;
}

static uint32_t option_row(uint32_t part, uint32_t before) {
    uint32_t row = part;
    for (uint32_t i = 0; i < before && i < sdk_a11y_row_cap; i++) {
        row += told[i] == part ? basic_halves : 0;
    }
    if (before < sdk_a11y_row_cap) {
        told[before] = part;
    }
    return row;
}

static void tell_option(const Painting *painting, uint32_t index, SdkPoint corner, uint32_t span) {
    SdkNode node = painting->node;
    uint32_t row = option_row(option_part(node, index), painting->place - 1);
    uint32_t entry = sdk_a11y_row(node, row, 0, many_of(node) ? sdk_role_checkbox : sdk_role_radio);
    uint32_t flags = sdk_a11y_has_checked | (painting->selected ? sdk_a11y_checked : 0) | (sdk_disabled(node) != 0 ? sdk_a11y_disabled : 0);
    sdk_a11y_row_box(entry, corner, sdk_size(span, sdk_token(sdk_token_control_height)));
    sdk_a11y_row_text(entry, option_label(index));
    sdk_a11y_row_position(entry, sdk_axis_vertical, painting->place, painting->count);
    sdk_a11y_row_state(entry, flags | (cursor_of(node) == index + 1 ? sdk_a11y_active : 0));
}

static void paint_option(const Painting *painting, uint32_t index, SdkPoint corner, uint32_t span) {
    if (chips(painting->node)) {
        paint_chip(painting, index, corner, span);
    } else {
        paint_check(painting, index, corner);
    }
    tell_option(painting, index, corner, span);
}

static void paint_options(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    BasicPlace place;
    place_start(node, sdk_width(size), &place);
    Painting painting = {node, sdk_width(size), pointed_option(node), 0, shown_count(node, place.query), false};
    for (uint32_t i = 0; i < count; i++) {
        if (!shown(node, i, place.query)) {
            continue;
        }
        uint32_t span = option_width(node, i, painting.width);
        SdkPoint offset = basic_place_next(&place, place.chips ? span : 0);
        SdkPoint corner = sdk_point(sdk_left(point) + sdk_left(offset), sdk_top(point) + sdk_top(offset));
        painting.place++;
        painting.selected = chosen(node, i);
        paint_option(&painting, i, corner, span);
    }
}

void basic_choice_paint(SdkNode node, SdkPoint point, SdkSize size) {
    place_cursor(node);
    basic_disable(node);
    sdk_text_draw(node, jui_basic_choice_label, point, sdk_style_caption | sdk_text_one_line);
    paint_filter(node, point, sdk_width(size));
    paint_options(node, point, size);
    paint_message(node, point, size);
    sdk_focus(node, point, size);
    sdk_a11y(node, many_of(node) ? sdk_role_group : sdk_role_radiogroup, jui_basic_choice_label);
    sdk_a11y_state(node, message_index(node) != 0 ? sdk_a11y_invalid : 0, sdk_slot_count);
}

static uint32_t toggle(SdkNode node, uint32_t index) {
    bool many = many_of(node);
    if (index >= sdk_option_count(node, jui_basic_choice_options)) {
        return 1;
    }
    set_cursor(node, index + 1);
    uint32_t option = sdk_option(jui_basic_choice_options, index, sdk_option_value);
    if (many) {
        sdk_list_flip(node, node, jui_basic_choice_value, option);
    } else {
        sdk_list_pick(node, node, jui_basic_choice_value, option);
    }
    return 1;
}

static uint32_t next_shown(SdkNode node, uint32_t cursor, bool back) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t query = read_query(node);
    uint32_t next = back ? cursor - 1 : cursor + 1;
    while (next != cursor_none && next <= count) {
        if (shown(node, next - 1, query)) {
            return next;
        }
        next += back ? UINT32_MAX : 1;
    }
    return cursor;
}

static uint32_t moved(SdkNode node, uint32_t key) {
    uint32_t cursor = cursor_of(node);
    bool back = cursor != cursor_none && (key == sdk_key_left || key == sdk_key_up);
    uint32_t next = next_shown(node, cursor, back);
    set_cursor(node, next == cursor && key == sdk_key_up && filtering(node) ? cursor_none : next);
    return 1;
}

static uint32_t edited(SdkNode node, uint32_t edit, uint32_t argument) {
    if (!filtering(node) || (argument == ' ' && !in_filter(node))) {
        return 0;
    }
    set_cursor(node, cursor_none);
    edit_filter(node);
    return sdk_text_edit(node, sdk_ref_local, edit, argument) != sdk_node_none ? 1 : 0;
}

static uint32_t pressed_cursor(SdkNode node, SdkPoint where) {
    uint32_t index = option_named(node, sdk_pressed_part(), index_at(node, where));
    if (index < sdk_option_count(node, jui_basic_choice_options)) {
        return index + 1;
    }
    uint32_t cursor = cursor_of(node);
    bool beside = filtering(node) && !over_filter(node, where);
    return !beside ? cursor_none : cursor == cursor_none ? next_shown(node, cursor, false) : cursor;
}

static uint32_t pointer_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press) {
        set_cursor(node, pressed_cursor(node, argument));
        if (over_filter(node, argument)) {
            edit_filter(node);
            return basic_editor_press(node, sdk_ref_local, query_style, argument);
        }
        return 1;
    }
    return argument != 0 && cursor_of(node) != cursor_none ? toggle(node, option_named(node, sdk_pressed_part(), cursor_of(node) - 1)) : 1;
}

static uint32_t part_of(SdkNode node, SdkPoint point) {
    uint32_t index = index_at(node, point);
    return index < sdk_option_count(node, jui_basic_choice_options) ? option_part(node, index) : 0;
}

static bool steps(SdkNode node, uint32_t key) {
    bool across = key == sdk_key_left || key == sdk_key_right;
    return key == sdk_key_up || key == sdk_key_down || (across && !in_filter(node));
}

static uint32_t key_event(SdkNode node, uint32_t key) {
    if (key == sdk_key_enter || (key == sdk_key_space && !in_filter(node))) {
        uint32_t cursor = cursor_of(node);
        bool holds = !in_filter(node) || read_query(node) > 0;
        return holds ? toggle(node, (cursor == cursor_none ? next_shown(node, cursor, false) : cursor) - 1) : 0;
    }
    if (key == sdk_key_backspace) {
        return edited(node, sdk_edit_erase_back, 0);
    }
    return steps(node, key) ? moved(node, key) : 0;
}

uint32_t basic_choice_event(SdkNode node, uint32_t kind, uint32_t argument) {
    place_cursor(node);
    if (kind == sdk_event_press || kind == sdk_event_release) {
        return pointer_event(node, kind, argument);
    }
    if (kind == sdk_event_text) {
        return edited(node, sdk_edit_insert, argument);
    }
    if (kind == sdk_event_part) {
        return part_of(node, argument);
    }
    return kind == sdk_event_key ? key_event(node, argument) : 0;
}
