#include "platform/linux/access/access.h"

#include <string.h>

#include "core/sdk/sdk.h"

enum { access_depth_cap = 64, word_bytes = 4, node_words = 12, header_words = 1, field_name = 9, field_value = 10, field_description = 11 };

void access_reset(AccessTree *tree) {
    tree->text_used = 0;
    tree->count = 0;
    tree->updates = 0;
    tree->refused = 0;
    tree->clipped = 0;
}

static uint32_t word_at(const uint8_t *bytes, uint32_t index) {
    uint32_t word = 0;
    memcpy(&word, bytes + (size_t)index * word_bytes, sizeof word);
    return word;
}

static uint32_t slot_of(const AccessTree *tree, uint32_t identity) {
    for (uint32_t i = 0; i < tree->count; i++) {
        if (tree->nodes[i].identity == identity) {
            return i;
        }
    }
    return tree->count;
}

static void remove_slot(AccessTree *tree, uint32_t slot) {
    if (slot < tree->count) {
        tree->count--;
        tree->nodes[slot] = tree->nodes[tree->count];
    }
}

static uint32_t position_bytes(const AccessNode *node) {
    return (node->flags & sdk_a11y_positioned) != 0 ? access_positions * word_bytes : 0u;
}

static uint32_t text_size(const AccessNode *node) {
    return position_bytes(node) + node->name_length + node->value_length + 2u;
}

static uint32_t lowest_from(const AccessTree *tree, uint32_t cursor) {
    uint32_t lowest = tree->count;
    for (uint32_t i = 0; i < tree->count; i++) {
        bool after = tree->nodes[i].text_at >= cursor;
        lowest = after && (lowest == tree->count || tree->nodes[i].text_at < tree->nodes[lowest].text_at) ? i : lowest;
    }
    return lowest;
}

static void compact(AccessTree *tree) {
    uint32_t cursor = 0;
    for (uint32_t slot = lowest_from(tree, cursor); slot < tree->count; slot = lowest_from(tree, cursor)) {
        AccessNode *node = &tree->nodes[slot];
        memmove(tree->text + cursor, tree->text + node->text_at, text_size(node));
        node->text_at = cursor;
        cursor += text_size(node);
    }
    tree->text_used = cursor;
}

static uint32_t room_for(AccessTree *tree, uint64_t wanted) {
    if (tree->text_used + wanted > access_text_bytes) {
        compact(tree);
    }
    return access_text_bytes - tree->text_used;
}

static uint32_t kept_of(uint32_t length, uint32_t room) {
    return length < room ? length : room;
}

static uint32_t words_before_text(const uint8_t *bytes) {
    return (word_at(bytes, 4) & sdk_a11y_positioned) != 0 ? node_words + access_positions : node_words;
}

static void write_text(char *target, const AccessNode *node, const uint8_t *bytes) {
    const uint8_t *text = bytes + (size_t)words_before_text(bytes) * word_bytes;
    uint32_t prefix = position_bytes(node);
    memcpy(target, bytes + node_words * word_bytes, prefix);
    memcpy(target + prefix, text, node->name_length);
    target[prefix + node->name_length] = 0;
    memcpy(target + prefix + node->name_length + 1, text + word_at(bytes, field_name), node->value_length);
    target[prefix + node->name_length + 1 + node->value_length] = 0;
}

static bool place_text(AccessTree *tree, AccessNode *node, const uint8_t *bytes) {
    uint32_t name = word_at(bytes, field_name);
    uint32_t value = word_at(bytes, field_value);
    uint32_t reserved = position_bytes(node) + 2u;
    uint32_t room = room_for(tree, (uint64_t)name + value + reserved);
    if (room < reserved) {
        return false;
    }
    node->name_length = kept_of(name, room - reserved);
    node->value_length = kept_of(value, room - reserved - node->name_length);
    node->clipped = node->name_length < name || node->value_length < value;
    tree->clipped += node->clipped ? 1u : 0u;
    node->text_at = tree->text_used;
    write_text(tree->text + node->text_at, node, bytes);
    tree->text_used += text_size(node);
    return true;
}

static void fill(AccessNode *node, const uint8_t *bytes) {
    memset(node, 0, sizeof *node);
    node->identity = word_at(bytes, 0);
    node->parent = word_at(bytes, 1);
    node->order = word_at(bytes, 2);
    node->role = word_at(bytes, 3);
    node->flags = word_at(bytes, 4);
    node->left = (int32_t)word_at(bytes, 5);
    node->top = (int32_t)word_at(bytes, 6);
    node->width = (int32_t)word_at(bytes, 7);
    node->height = (int32_t)word_at(bytes, 8);
}

static bool store(AccessTree *tree, const uint8_t *bytes) {
    remove_slot(tree, slot_of(tree, word_at(bytes, 0)));
    if ((word_at(bytes, 4) & sdk_a11y_removed) != 0) {
        return true;
    }
    if (tree->count == access_node_cap) {
        return false;
    }
    AccessNode *node = &tree->nodes[tree->count];
    fill(node, bytes);
    if (!place_text(tree, node, bytes)) {
        return false;
    }
    tree->count++;
    return true;
}

static uint32_t entry_bytes(const uint8_t *bytes, uint32_t room) {
    if (room < node_words * word_bytes) {
        return 0;
    }
    uint64_t text = (uint64_t)word_at(bytes, field_name) + word_at(bytes, field_value) + word_at(bytes, field_description);
    uint64_t size = (uint64_t)words_before_text(bytes) * word_bytes + (text + word_bytes - 1) / word_bytes * word_bytes;
    return size <= room ? (uint32_t)size : 0u;
}

bool access_apply(AccessTree *tree, const uint8_t *bytes, uint32_t length) {
    if (length < header_words * word_bytes) {
        return false;
    }
    uint32_t count = word_at(bytes, 0);
    uint32_t offset = header_words * word_bytes;
    bool good = true;
    for (uint32_t i = 0; i < count && good; i++) {
        uint32_t size = entry_bytes(bytes + offset, length - offset);
        good = size > 0 && store(tree, bytes + offset);
        offset += size;
    }
    tree->updates++;
    tree->refused += good ? 0u : 1u;
    return good;
}

static bool matches(const AccessNode *node, const char *text, const char *name, size_t length, bool prefix) {
    bool long_enough = prefix ? node->name_length >= length : node->name_length == length;
    return long_enough && memcmp(text, name, length) == 0;
}

const AccessNode *access_named(const AccessTree *tree, const char *name, bool prefix) {
    size_t length = strlen(name);
    const AccessNode *best = NULL;
    for (uint32_t i = 0; i < tree->count; i++) {
        const AccessNode *node = &tree->nodes[i];
        bool earlier = best == NULL || node->order < best->order;
        best = matches(node, access_name(tree, node), name, length, prefix) && earlier ? node : best;
    }
    return best;
}

const AccessNode *access_node(const AccessTree *tree, uint32_t identity) {
    uint32_t slot = slot_of(tree, identity);
    return slot < tree->count ? &tree->nodes[slot] : NULL;
}

const AccessNode *access_focused(const AccessTree *tree) {
    for (uint32_t i = 0; i < tree->count; i++) {
        if ((tree->nodes[i].flags & sdk_a11y_focused) != 0) {
            return &tree->nodes[i];
        }
    }
    return NULL;
}

const char *access_name(const AccessTree *tree, const AccessNode *node) {
    return tree->text + node->text_at + position_bytes(node);
}

uint32_t access_position(const AccessTree *tree, const AccessNode *node, uint32_t word) {
    if (position_bytes(node) == 0 || word >= access_positions) {
        return 0;
    }
    uint32_t value;
    memcpy(&value, tree->text + node->text_at + word * word_bytes, sizeof value);
    return value;
}

const char *access_value(const AccessTree *tree, const AccessNode *node) {
    return tree->text + node->text_at + position_bytes(node) + node->name_length + 1;
}

static bool point_inside(const AccessNode *node, int64_t across, int64_t down) {
    if (node->width <= 0 || node->height <= 0) {
        return false;
    }
    int64_t right = (int64_t)node->left + node->width;
    int64_t bottom = (int64_t)node->top + node->height;
    return across >= node->left && down >= node->top && across < right && down < bottom;
}

static bool hidden_node(const AccessNode *node) {
    return (node->flags & sdk_a11y_hidden) != 0;
}

static bool scroll_clips(uint32_t role) {
    return role == sdk_role_list || role == sdk_role_grid || role == sdk_role_log || role == sdk_role_tree || role == sdk_role_listbox;
}

static bool blocking_node(const AccessNode *node) {
    uint32_t role = node->role;
    bool overlay = role == sdk_role_dialog || role == sdk_role_menu || role == sdk_role_menuitem || role == sdk_role_listbox ||
                   role == sdk_role_option || role == sdk_role_alert || role == sdk_role_status;
    return overlay || (role == sdk_role_group && (node->flags & sdk_a11y_focusable) != 0);
}

static bool related(const AccessTree *tree, uint32_t ancestor, const AccessNode *node) {
    uint32_t current = node->identity;
    for (uint32_t depth = 0; depth < access_depth_cap; depth++) {
        if (current == ancestor) {
            return true;
        }
        const AccessNode *parent = access_node(tree, current);
        if (parent == NULL) {
            return false;
        }
        current = parent->parent;
    }
    return false;
}

static uint32_t path_to_root(const AccessTree *tree, const AccessNode *node, uint32_t *path) {
    uint32_t count = 0;
    const AccessNode *current = node;
    while (current != NULL && count < access_depth_cap) {
        path[count++] = current->identity;
        current = access_node(tree, current->parent);
    }
    return count;
}

static bool drawn_before(const AccessNode *first, const AccessNode *second) {
    return first->order < second->order || (first->order == second->order && first->identity < second->identity);
}

static bool comes_after(const AccessTree *tree, const AccessNode *first, const AccessNode *second) {
    uint32_t first_path[access_depth_cap];
    uint32_t second_path[access_depth_cap];
    uint32_t first_count = path_to_root(tree, first, first_path);
    uint32_t second_count = path_to_root(tree, second, second_path);
    int32_t first_at = (int32_t)first_count - 1;
    int32_t second_at = (int32_t)second_count - 1;
    while (first_at >= 0 && second_at >= 0 && first_path[first_at] == second_path[second_at]) {
        first_at--;
        second_at--;
    }
    if (first_at < 0 || second_at < 0) {
        return second_at < 0 && first_at >= 0;
    }
    const AccessNode *first_child = access_node(tree, first_path[first_at]);
    const AccessNode *second_child = access_node(tree, second_path[second_at]);
    return first_child != NULL && second_child != NULL && !drawn_before(first_child, second_child);
}

static bool clipped_by_scroll(const AccessTree *tree, const AccessNode *node, int64_t across, int64_t down) {
    const AccessNode *parent = access_node(tree, node->parent);
    for (uint32_t depth = 0; parent != NULL && depth < access_depth_cap; depth++) {
        if (scroll_clips(parent->role) && !point_inside(parent, across, down)) {
            return true;
        }
        parent = access_node(tree, parent->parent);
    }
    return false;
}

bool access_reaches(const AccessTree *tree, const AccessNode *node) {
    if (node == NULL || hidden_node(node) || node->width <= 0 || node->height <= 0) {
        return false;
    }
    if ((node->flags & ((uint32_t)1 << access_checked_bit)) != 0) {
        return (node->flags & ((uint32_t)1 << access_covered_bit)) == 0;
    }
    int64_t across = (int64_t)node->left + node->width / 2;
    int64_t down = (int64_t)node->top + node->height / 2;
    if (!point_inside(node, across, down) || clipped_by_scroll(tree, node, across, down)) {
        return false;
    }
    for (uint32_t index = 0; index < tree->count; index++) {
        const AccessNode *other = &tree->nodes[index];
        if (other == node || hidden_node(other) || !blocking_node(other)) {
            continue;
        }
        bool family = related(tree, other->identity, node) || related(tree, node->identity, other);
        if (!family && point_inside(other, across, down) && comes_after(tree, other, node)) {
            return false;
        }
    }
    return true;
}
