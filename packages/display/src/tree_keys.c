#include "parts.h"

static bool is_item(SdkNode node) {
    return node != sdk_node_none && sdk_kind(node) == display_tree_item;
}

static SdkNode sibling(SdkNode node, bool forward) {
    SdkNode parent = sdk_parent(node);
    uint32_t count = sdk_child_count(parent);
    uint32_t index = 0;
    while (index < count && sdk_child(parent, index) != node) {
        index++;
    }
    if (forward) {
        return index + 1 < count ? sdk_child(parent, index + 1) : sdk_node_none;
    }
    return index > 0 && index < count ? sdk_child(parent, index - 1) : sdk_node_none;
}

static SdkNode last_shown(SdkNode node) {
    while (display_tree_open(node)) {
        node = sdk_child(node, sdk_child_count(node) - 1);
    }
    return node;
}

static SdkNode below(SdkNode node) {
    if (display_tree_open(node)) {
        return sdk_child(node, 0);
    }
    for (; is_item(node); node = sdk_parent(node)) {
        SdkNode next = sibling(node, true);
        if (next != sdk_node_none) {
            return next;
        }
    }
    return sdk_node_none;
}

static SdkNode above(SdkNode node) {
    SdkNode before = sibling(node, false);
    if (before != sdk_node_none) {
        return last_shown(before);
    }
    return is_item(sdk_parent(node)) ? sdk_parent(node) : sdk_node_none;
}

static SdkNode end_of(SdkNode node, bool last) {
    SdkNode tree = sdk_parent(node);
    while (is_item(tree)) {
        tree = sdk_parent(tree);
    }
    uint32_t count = tree != sdk_node_none ? sdk_child_count(tree) : 0;
    if (count == 0) {
        return sdk_node_none;
    }
    return last ? last_shown(sdk_child(tree, count - 1)) : sdk_child(tree, 0);
}

static uint32_t move_to(SdkNode target) {
    if (target != sdk_node_none) {
        sdk_focus_move(target);
    }
    return 1;
}

static uint32_t opened(SdkNode node) {
    if (sdk_child_count(node) == 0) {
        return 0;
    }
    if (display_tree_open(node)) {
        return move_to(sdk_child(node, 0));
    }
    sdk_write_flag(node, display_tree_item_expanded, 1);
    return 1;
}

static uint32_t closed(SdkNode node) {
    if (display_tree_open(node)) {
        sdk_write_flag(node, display_tree_item_expanded, 0);
        return 1;
    }
    return is_item(sdk_parent(node)) ? move_to(sdk_parent(node)) : 0;
}

uint32_t display_item_key(SdkNode node, uint32_t key) {
    switch (key) {
    case sdk_key_right: return opened(node);
    case sdk_key_left: return closed(node);
    case sdk_key_down: return move_to(below(node));
    case sdk_key_up: return move_to(above(node));
    case sdk_key_home: return move_to(end_of(node, false));
    case sdk_key_end: return move_to(end_of(node, true));
    default: return 0;
    }
}
