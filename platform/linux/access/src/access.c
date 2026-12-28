#include "platform/linux/access/access.h"

#include <string.h>

#include "core/sdk/sdk.h"

enum {
    word_bytes = 4,
    node_words = 12,
    header_words = 1,
    field_name = 9,
    field_value = 10,
    field_description = 11,
    continuation_mask = 0xc0,
    continuation_mark = 0x80
};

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

static uint32_t description_bytes(const AccessNode *node) {
    return node->description_length > 0 ? (uint32_t)node->description_length + 1u : 0u;
}

static uint32_t description_room(uint32_t description) {
    return description > 0 ? description + 1u : 0u;
}

static uint32_t text_size(const AccessNode *node) {
    return position_bytes(node) + node->name_length + node->value_length + 2u + description_bytes(node);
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

static uint32_t kept_of(const uint8_t *text, uint32_t length, uint32_t room) {
    if (length <= room) {
        return length;
    }
    uint32_t kept = room;
    while (kept > 0 && (text[kept] & continuation_mask) == continuation_mark) {
        kept--;
    }
    return kept;
}

static uint32_t words_before_text(const uint8_t *bytes) {
    return (word_at(bytes, 4) & sdk_a11y_positioned) != 0 ? node_words + access_positions : node_words;
}

static void write_text(char *target, const AccessNode *node, const uint8_t *bytes) {
    const uint8_t *text = bytes + (size_t)words_before_text(bytes) * word_bytes;
    uint32_t prefix = position_bytes(node);
    uint32_t value_at = prefix + node->name_length + 1u;
    memcpy(target, bytes + node_words * word_bytes, prefix);
    memcpy(target + prefix, text, node->name_length);
    target[prefix + node->name_length] = 0;
    memcpy(target + value_at, text + word_at(bytes, field_name), node->value_length);
    target[value_at + node->value_length] = 0;
    if (node->description_length > 0) {
        uint32_t description_at = value_at + node->value_length + 1u;
        uint32_t source_at = word_at(bytes, field_name) + word_at(bytes, field_value);
        memcpy(target + description_at, text + source_at, node->description_length);
        target[description_at + node->description_length] = 0;
    }
}

static uint32_t description_offset(const AccessNode *node) {
    return node->text_at + position_bytes(node) + node->name_length + node->value_length + 2u;
}

static uint32_t drop_description(AccessTree *tree, AccessNode *node, uint64_t need) {
    uint32_t used = description_bytes(node);
    if (need >= used) {
        node->description_length = 0;
        return used;
    }
    char *desc = tree->text + description_offset(node);
    uint32_t kept = kept_of((const uint8_t *)desc, node->description_length, node->description_length - (uint32_t)need);
    if (kept == 0) {
        node->description_length = 0;
        return used;
    }
    uint32_t freed = (uint32_t)node->description_length - kept;
    desc[kept] = 0;
    node->description_length = (uint16_t)kept;
    return freed;
}

static uint32_t longest_description(const AccessTree *tree) {
    uint32_t best = tree->count;
    for (uint32_t i = 0; i < tree->count; i++) {
        bool longer = best == tree->count || tree->nodes[i].description_length > tree->nodes[best].description_length;
        best = tree->nodes[i].description_length > 0 && longer ? i : best;
    }
    return best;
}

static void reclaim_descriptions(AccessTree *tree, uint64_t need) {
    bool changed = false;
    while (need > 0) {
        uint32_t slot = longest_description(tree);
        if (slot == tree->count) {
            break;
        }
        uint32_t freed = drop_description(tree, &tree->nodes[slot], need);
        need = freed >= need ? 0 : need - freed;
        changed = true;
    }
    if (changed) {
        compact(tree);
    }
}

static bool place_text(AccessTree *tree, AccessNode *node, const uint8_t *bytes) {
    const uint8_t *text = bytes + (size_t)words_before_text(bytes) * word_bytes;
    uint32_t name = word_at(bytes, field_name);
    uint32_t value = word_at(bytes, field_value);
    uint32_t description = word_at(bytes, field_description);
    uint32_t reserved = position_bytes(node) + 2u;
    uint64_t needed = (uint64_t)reserved + name + value;
    uint32_t room = room_for(tree, needed + description_room(description));
    if (room < needed) {
        reclaim_descriptions(tree, needed - room);
        room = access_text_bytes - tree->text_used;
    }
    if (room < reserved) {
        return false;
    }
    node->name_length = kept_of(text, name, room - reserved);
    node->value_length = kept_of(text + name, value, room - reserved - node->name_length);
    uint32_t remaining = room - reserved - node->name_length - node->value_length;
    node->description_length = (uint16_t)(remaining > 1u ? kept_of(text + name + value, description, remaining - 1u) : 0u);
    bool flagged = (node->flags & sdk_a11y_shortened) != 0;
    node->clipped = flagged || node->name_length < name || node->value_length < value;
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

bool access_protects(const AccessTree *tree) {
    for (uint32_t i = 0; i < tree->count; i++) {
        if ((tree->nodes[i].flags & sdk_a11y_protected) != 0) {
            return true;
        }
    }
    return false;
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

const char *access_description(const AccessTree *tree, const AccessNode *node) {
    return node->description_length > 0 ? tree->text + description_offset(node) : "";
}
