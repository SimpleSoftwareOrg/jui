#include <stddef.h>
#include <string.h>

#include "conformance/tests/tree/tree.h"
#include "rt/conv.h"

void vtree_open(VTree *tree) {
    tree->free_head = 0;
    tree->high_water = 1;
    tree->text_used = 0;
    tree->cursor = 0;
    tree->root = 0;
    tree->failed = false;
    tree->kind[0] = vtree_free;
}

static uint32_t take_node(VTree *tree) {
    uint32_t node = tree->free_head;
    if (node != 0) {
        tree->free_head = tree->next[node];
        return node;
    }
    if (tree->high_water >= vtree_node_cap) {
        tree->failed = true;
        return 0;
    }
    node = tree->high_water;
    tree->high_water++;
    return node;
}

uint32_t vtree_add(VTree *tree, uint32_t kind) {
    uint32_t node = take_node(tree);
    if (node == 0) {
        return 0;
    }
    tree->kind[node] = conv_low_u8(kind);
    tree->parent[node] = 0;
    tree->first[node] = 0;
    tree->last[node] = 0;
    tree->next[node] = 0;
    tree->prev[node] = 0;
    tree->count[node] = 0;
    tree->key_length[node] = 0;
    tree->text_length[node] = 0;
    tree->number[node] = 0.0;
    return node;
}

static bool store_text(VTree *tree, VText text, uint32_t *start) {
    if (text.length > vtree_text_bytes - tree->text_used) {
        tree->failed = true;
        return false;
    }
    *start = tree->text_used;
    if (text.length > 0) {
        memcpy(tree->text + tree->text_used, text.bytes, text.length);
    }
    tree->text_used += text.length;
    return true;
}

uint32_t vtree_add_text(VTree *tree, uint32_t kind, VText text) {
    uint32_t node = vtree_add(tree, kind);
    if (node != 0 && store_text(tree, text, &tree->text_start[node])) {
        tree->text_length[node] = text.length;
    }
    return node;
}

uint32_t vtree_add_number(VTree *tree, double number) {
    uint32_t node = vtree_add(tree, vtree_number);
    if (node != 0) {
        tree->number[node] = number;
    }
    return node;
}

void vtree_set_key(VTree *tree, uint32_t node, VText key) {
    if (node != 0 && store_text(tree, key, &tree->key_start[node])) {
        tree->key_length[node] = key.length;
    }
}

VText vtree_key(const VTree *tree, uint32_t node) {
    VText text = {tree->text + tree->key_start[node], tree->key_length[node]};
    return text;
}

VText vtree_text(const VTree *tree, uint32_t node) {
    VText text = {tree->text + tree->text_start[node], tree->text_length[node]};
    return text;
}

VText vtree_cstring(const char *text) {
    VText result = {(const uint8_t *)text, conv_at_most_u32(strlen(text))};
    return result;
}

bool vtree_same_text(VText left, VText right) {
    return left.length == right.length && (left.length == 0 || memcmp(left.bytes, right.bytes, left.length) == 0);
}

void vtree_append(VTree *tree, uint32_t parent, uint32_t child) {
    if (parent == 0 || child == 0) {
        return;
    }
    tree->parent[child] = parent;
    tree->prev[child] = tree->last[parent];
    tree->next[child] = 0;
    if (tree->last[parent] != 0) {
        tree->next[tree->last[parent]] = child;
    } else {
        tree->first[parent] = child;
    }
    tree->last[parent] = child;
    tree->count[parent]++;
}

static void unlink_node(VTree *tree, uint32_t parent, uint32_t node) {
    if (tree->prev[node] != 0) {
        tree->next[tree->prev[node]] = tree->next[node];
    } else {
        tree->first[parent] = tree->next[node];
    }
    if (tree->next[node] != 0) {
        tree->prev[tree->next[node]] = tree->prev[node];
    } else {
        tree->last[parent] = tree->prev[node];
    }
}

void vtree_detach(VTree *tree, uint32_t node) {
    uint32_t parent = tree->parent[node];
    if (parent == 0) {
        return;
    }
    unlink_node(tree, parent, node);
    tree->count[parent]--;
    tree->parent[node] = 0;
    tree->next[node] = 0;
    tree->prev[node] = 0;
}

uint32_t vtree_member(const VTree *tree, uint32_t object, VText key) {
    if (object == 0 || tree->kind[object] != vtree_object) {
        return 0;
    }
    for (uint32_t child = tree->first[object]; child != 0; child = tree->next[child]) {
        if (vtree_same_text(vtree_key(tree, child), key)) {
            return child;
        }
    }
    return 0;
}

uint32_t vtree_item(const VTree *tree, uint32_t array, uint32_t index) {
    if (array == 0 || tree->kind[array] != vtree_array) {
        return 0;
    }
    uint32_t child = tree->first[array];
    for (uint32_t position = 0; child != 0 && position < index; position++) {
        child = tree->next[child];
    }
    return child;
}
