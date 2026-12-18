#include <stddef.h>
#include <string.h>

#include "conformance/tests/tree/tree.h"

static const double relative_tolerance = 1e-9;

static uint32_t deepest(const VTree *tree, uint32_t node) {
    uint32_t cursor = node;
    while (tree->first[cursor] != 0) {
        cursor = tree->first[cursor];
    }
    return cursor;
}

static void give_node(VTree *tree, uint32_t node) {
    tree->kind[node] = vtree_free;
    tree->next[node] = tree->free_head;
    tree->free_head = node;
}

void vtree_release(VTree *tree, uint32_t root) {
    if (root == 0 || tree->kind[root] == vtree_free) {
        return;
    }
    vtree_detach(tree, root);
    uint32_t node = deepest(tree, root);
    while (node != root) {
        uint32_t parent = tree->parent[node];
        uint32_t next = tree->next[node];
        give_node(tree, node);
        node = next != 0 ? deepest(tree, next) : parent;
    }
    give_node(tree, root);
}

static void insert_before(VTree *tree, uint32_t anchor, uint32_t node) {
    uint32_t parent = tree->parent[anchor];
    tree->parent[node] = parent;
    tree->prev[node] = tree->prev[anchor];
    tree->next[node] = anchor;
    if (tree->prev[anchor] != 0) {
        tree->next[tree->prev[anchor]] = node;
    } else {
        tree->first[parent] = node;
    }
    tree->prev[anchor] = node;
    tree->count[parent]++;
}

void vtree_replace(VTree *tree, uint32_t old_node, uint32_t new_node) {
    if (new_node == 0) {
        return;
    }
    if (tree->parent[old_node] != 0) {
        insert_before(tree, old_node, new_node);
        tree->key_start[new_node] = tree->key_start[old_node];
        tree->key_length[new_node] = tree->key_length[old_node];
    }
    vtree_release(tree, old_node);
}

void vtree_put(VTree *tree, uint32_t object, uint32_t child) {
    uint32_t existing = vtree_member(tree, object, vtree_key(tree, child));
    if (existing != 0) {
        vtree_replace(tree, existing, child);
        return;
    }
    vtree_append(tree, object, child);
}

static uint32_t following(const VTree *tree, uint32_t node, uint32_t root) {
    if (tree->first[node] != 0) {
        return tree->first[node];
    }
    for (uint32_t cursor = node; cursor != root; cursor = tree->parent[cursor]) {
        if (tree->next[cursor] != 0) {
            return tree->next[cursor];
        }
    }
    return 0;
}

static uint32_t clone_one(VTree *tree, uint32_t node) {
    uint32_t copy = vtree_add(tree, tree->kind[node]);
    if (copy != 0) {
        tree->number[copy] = tree->number[node];
        tree->text_start[copy] = tree->text_start[node];
        tree->text_length[copy] = tree->text_length[node];
        tree->key_start[copy] = tree->key_start[node];
        tree->key_length[copy] = tree->key_length[node];
    }
    return copy;
}

uint32_t vtree_copy(VTree *tree, uint32_t root) {
    if (root == 0) {
        return 0;
    }
    uint32_t copy = clone_one(tree, root);
    tree->mate[root] = copy;
    for (uint32_t node = following(tree, root, root); node != 0 && copy != 0; node = following(tree, node, root)) {
        uint32_t twin = clone_one(tree, node);
        vtree_append(tree, tree->mate[tree->parent[node]], twin);
        tree->mate[node] = twin;
    }
    return copy;
}

static bool is_null(const VTree *tree, uint32_t node) {
    return node == 0 || tree->kind[node] == vtree_null;
}

static uint32_t live_members(const VTree *tree, uint32_t object) {
    uint32_t live = 0;
    for (uint32_t child = tree->first[object]; child != 0; child = tree->next[child]) {
        live += is_null(tree, child) ? 0 : 1;
    }
    return live;
}

static bool numbers_close(double left, double right) {
    double difference = left > right ? left - right : right - left;
    double left_size = left < 0 ? -left : left;
    double right_size = right < 0 ? -right : right;
    double scale = left_size > right_size ? left_size : right_size;
    return left == right || difference <= scale * relative_tolerance;
}

static bool same_value(const VTree *tree, uint32_t left, uint32_t right) {
    switch (tree->kind[left]) {
    case vtree_number:
    case vtree_slot:
        return numbers_close(tree->number[left], tree->number[right]);
    case vtree_string:
        return vtree_same_text(vtree_text(tree, left), vtree_text(tree, right));
    case vtree_object:
        return live_members(tree, left) == live_members(tree, right);
    case vtree_array:
        return tree->count[left] == tree->count[right];
    default:
        return true;
    }
}

static bool same_shape(const VTree *tree, uint32_t left, uint32_t right) {
    if (is_null(tree, left) || is_null(tree, right)) {
        return is_null(tree, left) && is_null(tree, right);
    }
    return tree->kind[left] == tree->kind[right] && same_value(tree, left, right);
}

static uint32_t partner(const VTree *tree, uint32_t node) {
    uint32_t parent = tree->parent[node];
    uint32_t mate = tree->mate[parent];
    if (tree->kind[parent] == vtree_array) {
        return tree->prev[node] == 0 ? tree->first[mate] : tree->next[tree->mate[tree->prev[node]]];
    }
    return vtree_member(tree, mate, vtree_key(tree, node));
}

bool vtree_equal(VTree *tree, uint32_t left, uint32_t right) {
    if (!same_shape(tree, left, right)) {
        return false;
    }
    if (is_null(tree, left)) {
        return true;
    }
    tree->mate[left] = right;
    for (uint32_t node = following(tree, left, left); node != 0; node = following(tree, node, left)) {
        uint32_t mate = partner(tree, node);
        if (!same_shape(tree, node, mate)) {
            return false;
        }
        tree->mate[node] = mate;
    }
    return true;
}
