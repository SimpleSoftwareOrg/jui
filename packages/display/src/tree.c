#include "parts.h"
#include "packages/shared/shared.h"

enum {
    tree_width = 240,
    minus_parts = 8,
    part_name = 1,
    part_arrow = 2
};

static uint32_t stacked(SdkNode node) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height += sdk_height(sdk_child_size(sdk_child(node, i)));
    }
    return height;
}

static void stack_children(SdkNode node, SdkPoint point, uint32_t width, uint32_t selection) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t height = sdk_height(sdk_child_size(child));
        sdk_set_state(child, selection);
        sdk_place(child, sdk_point(sdk_left(point), top), sdk_size(width, height));
        top += height;
    }
}

static bool selected(SdkNode node) {
    return sdk_text_length(node, display_tree_item_key) > 0 && sdk_state(node) == sdk_text_hash(node, display_tree_item_key);
}

static uint32_t item_box(SdkNode node) {
    uint32_t states = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    states |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    states |= sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0;
    return (selected(node) ? sdk_box_selection : sdk_box_button_borderless) | states << sdk_variant_shift;
}

SdkSize display_tree_measure(SdkNode node, SdkSize max) {
    return sdk_size(display_fill(max, tree_width), stacked(node));
}

void display_tree_paint(SdkNode node, SdkPoint point, SdkSize size) {
    stack_children(node, point, sdk_width(size), sdk_text_hash(node, display_tree_selection));
    sdk_a11y(node, sdk_role_tree, sdk_slot_count);
}

bool display_tree_open(SdkNode node) {
    return sdk_child_count(node) > 0 && sdk_number(node, display_tree_item_expanded) != 0;
}

void display_item_constrain(SdkNode node, SdkSize max) {
    bool open = display_tree_open(node);
    SdkSize inner = sdk_size(sdk_width(max) - display_less(sdk_width(max), display_indent), sdk_height(max));
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (open) {
            sdk_constrain(sdk_child(node, i), inner);
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

SdkSize display_item_measure(SdkNode node, SdkSize max) {
    uint32_t below = display_tree_open(node) ? stacked(node) : 0;
    return sdk_size(display_fill(max, tree_width), sdk_token(sdk_token_control_height) + below);
}

static void paint_toggle(SdkNode node, SdkPoint point, uint32_t line) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint corner = sdk_point(sdk_left(point) + display_centered(display_indent, icon), sdk_top(point) + display_centered(line, icon));
    if (!display_tree_open(node)) {
        sdk_icon(corner, sdk_size(icon, icon), 1, sdk_style_body);
        return;
    }
    uint32_t thick = display_more(icon / minus_parts, display_halves);
    sdk_rect(sdk_point(sdk_left(corner) + icon / display_halves / display_halves, sdk_top(corner) + display_centered(icon, thick)),
             sdk_size(icon / display_halves, thick), sdk_box_caret);
}

static void paint_label(SdkNode node, SdkPoint point, SdkSize row) {
    uint32_t line = sdk_height(row);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t left = sdk_left(point) + display_indent;
    int32_t sign = shared_icon_of(sdk_number(node, display_tree_item_icon));
    if (sign != shared_icon_none) {
        sdk_icon(sdk_point(left, sdk_top(point) + display_centered(line, icon)), sdk_size(icon, icon), (uint32_t)sign, sdk_style_body);
        left += icon + sdk_token(sdk_token_gap);
    }
    SdkPoint text = sdk_point(left, sdk_top(point) + display_centered(line, sdk_token(sdk_token_line_height_body)));
    uint32_t inner = sdk_width(row) - display_less(sdk_width(row), left - sdk_left(point));
    sdk_text_draw_width(node, display_tree_item_label, text, sdk_style_body | sdk_text_one_line | inner << sdk_text_width_shift);
}

static bool guided(SdkNode item) {
    SdkNode tree = sdk_parent(item);
    while (tree != sdk_node_none && sdk_kind(tree) == display_tree_item) {
        tree = sdk_parent(tree);
    }
    return tree != sdk_node_none && sdk_kind(tree) == display_tree && sdk_number(tree, display_tree_lines) != 0;
}

static void paint_guides(SdkNode node, SdkPoint point, uint32_t line) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t rail = sdk_left(point) + display_centered(display_indent, thin);
    uint32_t top = sdk_top(point) + line;
    uint32_t last = top;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        last = top + line / display_halves;
        sdk_rect(sdk_point(rail, last), sdk_size(display_indent / display_halves, thin), sdk_box_divider);
        top += sdk_height(sdk_child_size(sdk_child(node, i)));
    }
    uint32_t start = sdk_top(point) + line;
    sdk_rect(sdk_point(rail, start), sdk_size(thin, last - display_less(last, start) + thin), sdk_box_divider);
}

void display_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t line = sdk_token(sdk_token_control_height);
    sdk_rect(point, sdk_size(sdk_width(size), line), item_box(node));
    if (sdk_child_count(node) > 0) {
        paint_toggle(node, point, line);
    }
    paint_label(node, point, sdk_size(sdk_width(size), line));
    if (display_tree_open(node) && guided(node)) {
        paint_guides(node, point, line);
    }
    if (display_tree_open(node)) {
        uint32_t inner = sdk_width(size) - display_less(sdk_width(size), display_indent);
        stack_children(node, sdk_point(sdk_left(point) + display_indent, sdk_top(point) + line), inner, sdk_state(node));
    }
    sdk_focus(node, point, sdk_size(sdk_width(size), line));
    sdk_a11y(node, sdk_role_treeitem, display_tree_item_label);
    uint32_t parent = sdk_child_count(node) > 0 ? sdk_a11y_has_expanded : 0;
    uint32_t open = display_tree_open(node) ? sdk_a11y_expanded : 0;
    sdk_a11y_state(node, sdk_a11y_has_selected | (selected(node) ? sdk_a11y_selected : 0) | parent | open, sdk_slot_count);
}

static uint32_t toggle(SdkNode node, uint32_t open) {
    if (sdk_child_count(node) == 0) {
        return 0;
    }
    sdk_write_flag(node, display_tree_item_expanded, open);
    return 1;
}

void display_select(SdkNode item) {
    SdkNode tree = sdk_parent(item);
    while (tree != sdk_node_none && sdk_kind(tree) == display_tree_item) {
        tree = sdk_parent(tree);
    }
    if (tree != sdk_node_none && sdk_kind(tree) == display_tree && sdk_text_length(item, display_tree_item_key) > 0) {
        if (sdk_text_hash(tree, display_tree_selection) != sdk_text_hash(item, display_tree_item_key)) {
            sdk_write_to(item, tree, display_tree_selection, display_tree_item_key);
        }
        (void)sdk_action(tree, display_tree_action);
    }
}

static bool activates(uint32_t kind, uint32_t argument) {
    bool released = kind == sdk_event_release && argument != 0;
    return released || (kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space));
}

static uint32_t key_or_letter(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_key) {
        return display_item_key(node, argument);
    }
    return kind == sdk_event_text ? display_item_letter(node, argument) : 0;
}

uint32_t display_item_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_part) {
        return sdk_left(argument) < display_indent ? part_arrow : part_name;
    }
    if (key_or_letter(node, kind, argument) != 0) {
        return 1;
    }
    if (kind == sdk_event_press && sdk_left(argument) < display_indent) {
        return toggle(node, display_tree_open(node) ? 0 : 1);
    }
    if (!activates(kind, argument)) {
        return kind == sdk_event_press ? 1 : 0;
    }
    display_select(node);
    return 1;
}
