#include "parts.h"

enum {
    choice_width = 240,
    cursor_none = 0,
    cursor_mask = 0xFF,
    query_shift = 8,
    query_cap = 3,
    byte_bits = 8,
    byte_mask = 0xFF,
    label_scan = 256,
    printable_first = 0x21,
    printable_last = 0x7E
};

typedef struct {
    SdkNode node;
    uint32_t width;
    uint32_t pointed;
} Painting;

typedef struct {
    uint32_t row;
    uint32_t gap;
    uint32_t width;
    uint32_t left;
    uint32_t top;
    bool chips;
    bool placed;
} OptionPlace;

static uint32_t cursor_of(SdkNode node) {
    return sdk_state(node) & cursor_mask;
}

static uint32_t query_of(SdkNode node) {
    return sdk_state(node) >> query_shift;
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
    sdk_set_state(node, query_of(node) << query_shift | (cursor & cursor_mask));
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

static uint32_t query_length(uint32_t query) {
    uint32_t length = 0;
    while (length < query_cap && (query >> length * byte_bits & byte_mask) != 0) {
        length++;
    }
    return length;
}

static uint32_t folded(uint32_t byte) {
    return byte >= 'A' && byte <= 'Z' ? byte - 'A' + 'a' : byte;
}

static bool filtering(SdkNode node) {
    return sdk_number(node, jui_basic_choice_filterable) != 0;
}

static uint32_t label_height(SdkNode node) {
    bool labelled = sdk_text_length(node, jui_basic_choice_label) > 0;
    return labelled ? sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap) : 0;
}

static bool chips(SdkNode node) {
    return sdk_number(node, jui_basic_choice_display) == jui_basic_choice_chips;
}

static uint32_t option_label(uint32_t index) {
    return sdk_option(jui_basic_choice_options, index, sdk_option_label);
}

static bool starts_at(SdkNode node, uint32_t label, uint32_t start, uint32_t query) {
    for (uint32_t i = 0; i < query_length(query); i++) {
        uint32_t byte = sdk_text_byte(node, label, start + i);
        if (byte == sdk_byte_end || folded(byte) != (query >> i * byte_bits & byte_mask)) {
            return false;
        }
    }
    return true;
}

static bool shown(SdkNode node, uint32_t index) {
    uint32_t query = query_of(node);
    if (!filtering(node) || query == 0) {
        return true;
    }
    uint32_t label = option_label(index);
    for (uint32_t start = 0; start < label_scan && sdk_text_byte(node, label, start) != sdk_byte_end; start++) {
        if (starts_at(node, label, start, query)) {
            return true;
        }
    }
    return false;
}

static uint32_t filter_height(SdkNode node) {
    return filtering(node) ? sdk_token(sdk_token_control_height) + sdk_token(sdk_token_gap) : 0;
}

static uint32_t option_width(SdkNode node, uint32_t index, uint32_t width) {
    uint32_t text = sdk_width(sdk_text_size(node, option_label(index), sdk_style_body, 0));
    if (chips(node)) {
        uint32_t chip = text + sdk_token(sdk_token_control_padding) * basic_halves;
        return width > 0 && chip > width ? width : chip;
    }
    return sdk_token(sdk_token_check_size) + sdk_token(sdk_token_gap) + text;
}

static OptionPlace place_start(SdkNode node, uint32_t width) {
    uint32_t gap = sdk_token(sdk_token_gap);
    return (OptionPlace){
        sdk_token(sdk_token_control_height) + gap,
        gap,
        width,
        0,
        label_height(node) + filter_height(node),
        chips(node),
        false,
    };
}

static SdkPoint place_next(OptionPlace *place, uint32_t span) {
    bool wrap = !place->chips ? place->placed : place->left > 0 && place->left + span > place->width;
    place->top += wrap ? place->row : 0;
    place->left = wrap ? 0 : place->left;
    SdkPoint corner = sdk_point(place->left, place->top);
    place->left += span + place->gap;
    place->placed = true;
    return corner;
}

static uint32_t content_height(SdkNode node, uint32_t width) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t control = sdk_token(sdk_token_control_height);
    OptionPlace place = place_start(node, width);
    uint32_t height = place.top;
    for (uint32_t i = 0; i < count; i++) {
        if (!shown(node, i)) {
            continue;
        }
        uint32_t span = place.chips ? option_width(node, i, width) : 0;
        height = sdk_top(place_next(&place, span)) + control;
    }
    return height;
}

static bool many_of(SdkNode node) {
    return sdk_number(node, jui_basic_choice_variant) == jui_basic_choice_multiple;
}

static uint32_t message_index(SdkNode node) {
    return sdk_check_failed(node, jui_basic_choice_checks);
}

SdkSize basic_choice_measure(SdkNode node, SdkSize max) {
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : choice_width;
    uint32_t height = content_height(node, width);
    height += message_index(node) != 0 ? sdk_token(sdk_token_line_height_caption) : 0;
    return sdk_size(width, height);
}

static bool chosen(SdkNode node, uint32_t index) {
    return sdk_list_has(node, node, jui_basic_choice_value, sdk_option(jui_basic_choice_options, index, sdk_option_value)) != 0;
}

static uint32_t index_at(SdkNode node, SdkPoint where) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t height = sdk_token(sdk_token_control_height);
    OptionPlace place = place_start(node, width);
    for (uint32_t i = 0; i < count; i++) {
        if (!shown(node, i)) {
            continue;
        }
        uint32_t span = place.chips ? option_width(node, i, width) : 0;
        SdkPoint corner = place_next(&place, span);
        if (sdk_top(where) >= sdk_top(corner) && sdk_top(where) < sdk_top(corner) + height) {
            uint32_t hit = place.chips ? span : option_width(node, i, width);
            if (sdk_left(where) >= sdk_left(corner) && sdk_left(where) < sdk_left(corner) + hit) {
                return i;
            }
        }
    }
    return count;
}

static bool over_filter(SdkNode node) {
    SdkPoint where = sdk_hover_point(node);
    if (!filtering(node) || where == sdk_hover_none) {
        return false;
    }
    return sdk_top(where) >= label_height(node) && sdk_top(where) - label_height(node) < sdk_token(sdk_token_control_height);
}

static uint32_t pointed_option(SdkNode node) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    SdkPoint where = sdk_hover_point(node);
    uint32_t index = where == sdk_hover_none ? count : index_at(node, where);
    sdk_hover_takes(node, index < count ? 1 : over_filter(node) ? sdk_hover_text : 0);
    return index < count && sdk_pressed(node) != 0 && option_part(node, index) != sdk_pressed_part() ? count : index;
}

static uint32_t cursor_states(SdkNode node, uint32_t index, uint32_t pointed) {
    uint32_t states = basic_error(node, jui_basic_choice_checks) | (index == pointed ? sdk_variant_hover : 0);
    return states | (sdk_focus_visible(node) != 0 && cursor_of(node) == index + 1 ? sdk_variant_focused : 0);
}

static void paint_chip(const Painting *painting, uint32_t index, SdkPoint corner, uint32_t span) {
    SdkNode node = painting->node;
    bool selected = chosen(node, index);
    uint32_t height = sdk_token(sdk_token_control_height);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t box = (selected ? sdk_box_button_primary : sdk_box_button) | cursor_states(node, index, painting->pointed) << sdk_variant_shift;
    sdk_rect(corner, sdk_size(span, height), box);
    uint32_t top = sdk_top(corner) + basic_centered(height, sdk_token(sdk_token_line_height_body));
    SdkPoint text = sdk_point(sdk_left(corner) + padding, top);
    uint32_t inner = span > padding * basic_halves ? span - padding * basic_halves : 0;
    uint32_t style = (selected ? sdk_style_inverse : sdk_style_body) | sdk_text_one_line;
    sdk_text_draw_width(node, option_label(index), text, style | inner << sdk_text_width_shift);
}

static void paint_check(const Painting *painting, uint32_t index, SdkPoint corner) {
    SdkNode node = painting->node;
    uint32_t mark = sdk_token(sdk_token_check_size);
    uint32_t height = sdk_token(sdk_token_control_height);
    uint32_t box = (chosen(node, index) ? sdk_box_check_mark : sdk_box_check_off) | cursor_states(node, index, painting->pointed) << sdk_variant_shift;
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
    uint32_t line = sdk_token(sdk_token_line_height_caption);
    uint32_t top = sdk_height(size) > line ? sdk_height(size) - line : 0;
    SdkPoint below = sdk_point(sdk_left(point), sdk_top(point) + top);
    sdk_text_draw(node, sdk_option(jui_basic_choice_checks, failed - 1, sdk_option_message), below, sdk_style_note | sdk_text_one_line);
}

static void paint_filter(SdkNode node, SdkPoint point, uint32_t width) {
    if (!filtering(node)) {
        return;
    }
    uint32_t height = sdk_token(sdk_token_control_height);
    SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + label_height(node));
    uint32_t states = over_filter(node) ? sdk_variant_hover : 0;
    sdk_rect(corner, sdk_size(width, height), sdk_box_field | states << sdk_variant_shift);
    uint32_t query = query_of(node);
    sdk_scratch_clear();
    for (uint32_t i = 0; i < query_length(query); i++) {
        (void)sdk_scratch_put(query >> i * byte_bits & byte_mask);
    }
    uint32_t top = sdk_top(corner) + basic_centered(height, sdk_token(sdk_token_line_height_body));
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(sdk_left(corner) + sdk_token(sdk_token_control_padding), top), sdk_style_body | sdk_text_one_line);
}

static void paint_options(SdkNode node, SdkPoint point, SdkSize size) {
    Painting painting = {node, sdk_width(size), pointed_option(node)};
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    OptionPlace place = place_start(node, painting.width);
    for (uint32_t i = 0; i < count; i++) {
        if (!shown(node, i)) {
            continue;
        }
        uint32_t span = place.chips ? option_width(node, i, painting.width) : 0;
        SdkPoint offset = place_next(&place, span);
        SdkPoint corner = sdk_point(sdk_left(point) + sdk_left(offset), sdk_top(point) + sdk_top(offset));
        if (place.chips) {
            paint_chip(&painting, i, corner, span);
        } else {
            paint_check(&painting, i, corner);
        }
    }
}

void basic_choice_paint(SdkNode node, SdkPoint point, SdkSize size) {
    follow_options(node);
    basic_disable(node, jui_basic_choice_disabled);
    sdk_text_draw(node, jui_basic_choice_label, point, sdk_style_caption | sdk_text_one_line);
    paint_filter(node, point, sdk_width(size));
    paint_options(node, point, size);
    paint_message(node, point, size);
    sdk_focus(node, point, size);
    if (filtering(node) && sdk_focused(node) != 0 && cursor_of(node) == cursor_none) {
        sdk_key_editor(node, 0);
    }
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

static uint32_t step_shown(SdkNode node, uint32_t cursor, bool back) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    for (uint32_t i = 1; i <= count; i++) {
        uint32_t next = back ? cursor - i : cursor + i;
        if (back ? i > cursor : next >= count) {
            return cursor;
        }
        if (shown(node, next)) {
            return next;
        }
    }
    return cursor;
}

static uint32_t moved(SdkNode node, uint32_t key) {
    uint32_t count = sdk_option_count(node, jui_basic_choice_options);
    uint32_t cursor = cursor_of(node) == cursor_none ? 0 : cursor_of(node) - 1;
    bool back = key == sdk_key_left || key == sdk_key_up;
    uint32_t next = cursor_of(node) == cursor_none && shown(node, 0) ? 0 : step_shown(node, cursor, back);
    set_cursor(node, count > 0 ? next + 1 : cursor_none);
    return 1;
}

static uint32_t typed(SdkNode node, uint32_t code) {
    uint32_t query = query_of(node);
    uint32_t length = query_length(query);
    if (!filtering(node) || code < printable_first || code > printable_last || length >= query_cap) {
        return 0;
    }
    sdk_set_state(node, (query | folded(code) << length * byte_bits) << query_shift);
    return 1;
}

static uint32_t erased(SdkNode node) {
    uint32_t query = query_of(node);
    uint32_t length = query_length(query);
    if (!filtering(node) || length == 0) {
        return 0;
    }
    uint32_t kept = query & ~((uint32_t)byte_mask << (length - 1) * byte_bits);
    sdk_set_state(node, kept << query_shift);
    return 1;
}

static uint32_t pointer_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_press) {
        uint32_t index = option_named(node, sdk_pressed_part(), index_at(node, argument));
        set_cursor(node, index < sdk_option_count(node, jui_basic_choice_options) ? index + 1 : cursor_none);
        return 1;
    }
    return argument != 0 && cursor_of(node) != cursor_none ? toggle(node, option_named(node, sdk_pressed_part(), cursor_of(node) - 1)) : 1;
}

static uint32_t part_of(SdkNode node, SdkPoint point) {
    uint32_t index = index_at(node, point);
    return index < sdk_option_count(node, jui_basic_choice_options) ? option_part(node, index) : 0;
}

static uint32_t key_event(SdkNode node, uint32_t key) {
    if (key == sdk_key_space || key == sdk_key_enter) {
        return toggle(node, cursor_of(node) == cursor_none ? 0 : cursor_of(node) - 1);
    }
    if (key == sdk_key_backspace) {
        return erased(node);
    }
    bool arrow = key == sdk_key_left || key == sdk_key_right || key == sdk_key_up || key == sdk_key_down;
    return arrow ? moved(node, key) : 0;
}

uint32_t basic_choice_event(SdkNode node, uint32_t kind, uint32_t argument) {
    follow_options(node);
    if (kind == sdk_event_press || kind == sdk_event_release) {
        return pointer_event(node, kind, argument);
    }
    if (kind == sdk_event_text) {
        return typed(node, argument);
    }
    if (kind == sdk_event_part) {
        return part_of(node, argument);
    }
    return kind == sdk_event_key ? key_event(node, argument) : 0;
}
