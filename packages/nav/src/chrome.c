#include "parts.h"

void nav_mark_items(SdkNode node, uint32_t slot, uint32_t row) {
    uint32_t route = sdk_text_hash(node, slot);
    bool routed = sdk_text_length(node, slot) > 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        bool current = routed && sdk_text_length(child, nav_nav_item_route) > 0 && sdk_text_hash(child, nav_nav_item_route) == route;
        if (sdk_kind(child) == nav_nav_item) {
            sdk_set_state(child, (current ? nav_item_current : 0) | row);
        }
    }
}

static uint32_t bar_layout(void) {
    return nav_stack_word(sdk_axis_horizontal, sdk_justify_space_evenly, sdk_align_stretch);
}

void nav_edge_constrain(SdkNode node, SdkSize max) {
    (void)max;
    sdk_edge(node);
    nav_mark_items(node, nav_nav_bar_route, sdk_kind(node) == nav_nav_bar ? nav_item_bar : 0);
}

SdkSize nav_bar_measure(SdkNode node, SdkSize max) {
    SdkSize items = sdk_stack_measure(node, max, bar_layout());
    return sdk_size(sdk_width(max) < sdk_pack_mask ? sdk_width(max) : sdk_width(items), sdk_height(items));
}

static uint32_t shown_items(SdkNode node) {
    uint32_t shown = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        shown += sdk_child_size(sdk_child(node, i)) != 0 ? 1 : 0;
    }
    return shown;
}

static uint32_t item_share(uint32_t width, uint32_t shown) {
    uint32_t share = shown > 0 ? width / shown : 0;
    return share < nav_bar_item_most ? share : nav_bar_item_most;
}

static bool icons_only(SdkNode node, uint32_t room) {
    bool crowded = false;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (sdk_child_size(child) == 0) {
            continue;
        }
        if (sdk_kind(child) != nav_nav_item || sdk_number(child, nav_nav_item_icon) <= 0) {
            return false;
        }
        crowded = crowded || sdk_width(sdk_text_size(child, nav_nav_item_label, nav_item_words(sdk_state(child) | nav_item_current), 0)) > room;
    }
    return crowded;
}

static bool keeps_its_icon(SdkNode child) {
    uint32_t state = sdk_state(child);
    sdk_set_state(child, state | nav_item_icon_only);
    return (state & nav_item_current) != 0;
}

static void word_over_neighbours(SdkNode child, SdkPoint point, SdkSize size, uint32_t middle) {
    uint32_t state = sdk_state(child);
    uint32_t inset = sdk_token(sdk_token_gap) / nav_halves;
    uint32_t room = nav_minus(sdk_width(size), inset * nav_halves);
    uint32_t word = nav_less(sdk_width(sdk_text_size(child, nav_nav_item_label, nav_item_words(state), 0)), room);
    uint32_t least = sdk_left(point) + inset;
    uint32_t left = nav_less(nav_more(nav_minus(middle, word / nav_halves), least), least + room - word);
    sdk_text_draw_width(child, nav_nav_item_label, sdk_point(left, nav_item_words_top(point, size)),
                        nav_item_words(state) | sdk_text_one_line | word << sdk_text_width_shift);
}

static void place_shares(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t shown = shown_items(node);
    uint32_t share = item_share(sdk_width(size), shown);
    uint32_t left = sdk_left(point) + nav_centered(sdk_width(size), share * shown);
    bool alone = icons_only(node, nav_minus(share, sdk_token(sdk_token_gap)));
    bool named = false;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t width = sdk_child_size(child) != 0 ? share : 0;
        bool current = alone && width != 0 ? keeps_its_icon(child) : false;
        if (current && !named) {
            word_over_neighbours(child, point, size, left + share / nav_halves);
        }
        named = named || current;
        sdk_place(child, sdk_point(left, sdk_top(point)), width != 0 ? sdk_size(width, sdk_height(size)) : 0);
        left += width;
    }
}

void nav_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_surface);
    sdk_rect(point, sdk_size(sdk_width(size), sdk_token(sdk_token_border_width)), sdk_box_divider);
    nav_mark_items(node, nav_nav_bar_route, nav_item_bar);
    place_shares(node, point, size);
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

uint32_t nav_child_inset(SdkNode child) {
    return sdk_kind(child) == nav_nav_item || sdk_child_count(child) > 0 ? 0 : sdk_token(sdk_token_control_padding);
}

enum {
    nav_side_measure_foot = 1,
    nav_side_place_foot = 2,
    nav_side_steps = 3,
    nav_note_style = sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift,
    nav_note_cut_bit = 65536
};

static void cut_note(SdkNode node, uint32_t room, uint32_t cap) {
    uint32_t low = 0;
    uint32_t high = nav_note_safe_bytes;
    for (;;) {
        uint32_t mid = low < high ? (low + high + 1) / nav_halves : low;
        (void)nav_put_slot(node, nav_drawer_note, mid + 1);
        nav_put_text("\xE2\x80\xA6");
        bool fits = sdk_height(sdk_text_size(node, sdk_ref_scratch, nav_note_style, room)) <= cap;
        if (low == high) {
            return;
        }
        if (fits) {
            low = mid;
        } else {
            high = mid - 1;
        }
    }
}

static uint32_t note_measure(SdkNode node, uint32_t room, uint32_t flags) {
    if ((flags & nav_item_row) == 0 || room == 0 || sdk_text_length(node, nav_drawer_note) == 0) {
        return 0;
    }
    uint32_t cap = sdk_token(sdk_token_line_height_caption) * nav_halves;
    uint32_t full = sdk_height(sdk_text_size(node, nav_drawer_note, nav_note_style, room));
    return full > cap ? cap | nav_note_cut_bit : full;
}

static void paint_note(SdkNode node, SdkPoint spot, uint32_t room, uint32_t packed) {
    if (packed == 0) {
        return;
    }
    uint32_t height = packed & sdk_pack_mask;
    uint32_t slot = nav_drawer_note;
    if ((packed & nav_note_cut_bit) != 0) {
        cut_note(node, room, height);
        slot = sdk_ref_scratch;
    }
    sdk_text_draw_width(node, slot, spot, nav_note_style | sdk_text_uncut | room << sdk_text_width_shift);
    uint32_t entry = sdk_a11y_row(node, 0, 0, sdk_role_text);
    sdk_a11y_row_box(entry, spot, sdk_size(room, height));
    sdk_a11y_row_text(entry, nav_drawer_note);
}

static void place_side_child(SdkNode child, SdkPoint start, uint32_t width, uint32_t flags) {
    SdkSize size = sdk_child_size(child);
    uint32_t inset = (flags & nav_side_inset) != 0 ? nav_child_inset(child) : 0;
    sdk_place(child, sdk_point(sdk_left(start) + inset, sdk_top(start)), sdk_size(nav_minus(width, inset * nav_halves), sdk_height(size)));
}

static uint32_t walk_group(SdkNode node, SdkPoint start, uint32_t width, uint32_t flags) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t used = 0;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        bool item = sdk_kind(child) == nav_nav_item;
        if (size == 0 || (item && sdk_number(child, nav_nav_item_foot) != 0) != ((flags & nav_side_foot) != 0)) {
            continue;
        }
        used += seen != 0 ? ((flags & nav_item_dense) != 0 && item ? gap / nav_halves : gap) : 0;
        seen++;
        if (width != 0) {
            place_side_child(child, sdk_point(sdk_left(start), sdk_top(start) + used), width, flags);
        }
        used += sdk_height(size);
    }
    return used;
}

static uint32_t side_lead(uint32_t gap, uint32_t pad) {
    return pad + nav_icon_side() + gap;
}

static uint32_t side_note_room(uint32_t width, uint32_t gap, uint32_t pad) {
    uint32_t span = width != 0 ? width : nav_drawer_width - gap * nav_halves;
    return nav_minus(span, side_lead(gap, pad) + pad);
}

static uint32_t side_tail(uint32_t foot, uint32_t note, uint32_t gap) {
    return foot + (foot != 0 && note != 0 ? gap : 0) + note;
}

static bool side_tight(uint32_t foot, uint32_t flags) {
    return foot != 0 && (flags & nav_item_dense) != 0;
}

static uint32_t side_between(uint32_t head, uint32_t tail, uint32_t gap, bool tight) {
    return head != 0 && tail != 0 ? gap >> (tight ? 1 : 0) : 0;
}

static void side_access(SdkNode node, uint32_t foot, uint32_t flags) {
    uint32_t role = sdk_role_navigation;
    uint32_t name = sdk_slot_count;
    if ((flags & nav_side_dialog) != 0) {
        role = sdk_role_dialog;
        sdk_scratch_clear();
        nav_put_text("Navigation");
        name = sdk_ref_scratch;
    }
    sdk_a11y(node, role, name);
    if (foot != 0) {
        sdk_a11y_state(node, sdk_a11y_drawn_order, sdk_slot_count);
    }
}

uint32_t nav_side_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t flags) {
    uint32_t gap = sdk_token(sdk_token_gap), pad = sdk_token(sdk_token_control_padding);
    uint32_t width = sdk_width(size), room = side_note_room(width, gap, pad);
    uint32_t packed = note_measure(node, room, flags), note = packed & sdk_pack_mask;
    uint32_t head = 0, foot = 0, tail = 0, between = 0, top = 0;
    for (uint32_t step = 0; step < (width != 0 ? nav_side_steps : nav_side_place_foot); step++) {
        top = step == nav_side_place_foot ? nav_more(head + between, nav_minus(sdk_height(size), tail)) : 0;
        uint32_t used = walk_group(node, sdk_point(sdk_left(point), sdk_top(point) + top), step == nav_side_measure_foot ? 0 : width,
                                   flags | (step != 0 ? nav_side_foot : 0));
        head = step == 0 ? used : head;
        foot = step == nav_side_measure_foot ? used : foot;
        tail = side_tail(foot, note, gap);
        between = side_between(head, tail, gap, side_tight(foot, flags));
    }
    if (width != 0) {
        paint_note(node, sdk_point(sdk_left(point) + side_lead(gap, pad), sdk_top(point) + top + tail - note), room, packed);
        side_access(node, foot, flags);
    }
    return head + between + tail;
}

SdkSize nav_rail_measure(SdkNode node, SdkSize max) {
    (void)max;
    uint32_t width = nav_more(sdk_token(sdk_token_font_size_caption) * nav_rail_letters, nav_rail_width);
    return sdk_size(width, nav_side_place(node, 0, 0, 0));
}

void nav_rail_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_surface);
    nav_mark_items(node, nav_navigation_rail_route, 0);
    (void)nav_side_place(node, point, size, 0);
}
