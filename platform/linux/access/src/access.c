#include "platform/linux/access/access.h"

#include <string.h>

#include "core/sdk/sdk.h"

enum { word_bytes = 4, node_words = 11, header_words = 1, field_name = 9, field_value = 10 };

void access_reset(AccessTree *tree) {
    tree->count = 0;
    tree->updates = 0;
    tree->refused = 0;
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

static uint32_t copy_text(char *target, const uint8_t *source, uint32_t length) {
    uint32_t kept = length < access_text_bytes - 1 ? length : access_text_bytes - 1u;
    memcpy(target, source, kept);
    target[kept] = 0;
    return kept;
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
    const uint8_t *text = bytes + node_words * word_bytes;
    uint32_t name = word_at(bytes, field_name);
    node->name_length = copy_text(node->name, text, name);
    node->value_length = copy_text(node->value, text + name, word_at(bytes, field_value));
}

static bool store(AccessTree *tree, const uint8_t *bytes) {
    uint32_t identity = word_at(bytes, 0);
    uint32_t slot = slot_of(tree, identity);
    if ((word_at(bytes, 4) & sdk_a11y_removed) != 0) {
        remove_slot(tree, slot);
        return true;
    }
    if (slot == tree->count && tree->count == access_node_cap) {
        return false;
    }
    tree->count += slot == tree->count ? 1u : 0u;
    fill(&tree->nodes[slot], bytes);
    return true;
}

static uint32_t entry_bytes(const uint8_t *bytes, uint32_t room) {
    if (room < node_words * word_bytes) {
        return 0;
    }
    uint64_t text = (uint64_t)word_at(bytes, field_name) + word_at(bytes, field_value);
    uint64_t size = node_words * word_bytes + (text + word_bytes - 1) / word_bytes * word_bytes;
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

static bool matches(const AccessNode *node, const char *name, size_t length, bool prefix) {
    bool long_enough = prefix ? node->name_length >= length : node->name_length == length;
    return long_enough && memcmp(node->name, name, length) == 0;
}

const AccessNode *access_named(const AccessTree *tree, const char *name, bool prefix) {
    size_t length = strlen(name);
    const AccessNode *best = NULL;
    for (uint32_t i = 0; i < tree->count; i++) {
        const AccessNode *node = &tree->nodes[i];
        bool earlier = best == NULL || node->order < best->order;
        best = matches(node, name, length, prefix) && earlier ? node : best;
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
