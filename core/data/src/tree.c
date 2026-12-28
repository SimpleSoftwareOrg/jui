#include "tree.h"

#include <string.h>

static void clear_node(JuiData *data, uint32_t node, JuiKind kind) {
    data->parent[node] = jui_data_none;
    data->first[node] = jui_data_none;
    data->next[node] = jui_data_none;
    data->kind[node] = kind;
    data->slot[node] = 0;
    data->count[node] = 0;
    data->number[node].mantissa = 0;
    data->number[node].scale = 0;
}

uint32_t tree_alloc(JuiData *data, JuiKind kind) {
    uint32_t node = data->free_head;
    if (node == jui_data_none) {
        return jui_data_none;
    }
    data->free_head = data->next[node];
    data->used++;
    clear_node(data, node, kind);
    return node;
}

static void release(JuiData *data, uint32_t node) {
    jui_arena_drop(&data->arena, node);
    jui_arena_drop(&data->arena, jui_data_node_cap + node);
    data->kind[node] = jui_kind_absent;
    data->next[node] = data->free_head;
    data->free_head = node;
    data->used--;
}

static uint32_t deepest_first(const JuiData *data, uint32_t node) {
    while (data->first[node] != jui_data_none) {
        node = data->first[node];
    }
    return node;
}

void tree_free(JuiData *data, uint32_t node) {
    if (node == jui_data_none) {
        return;
    }
    uint32_t top = node;
    uint32_t current = deepest_first(data, top);
    while (current != top) {
        uint32_t sibling = data->next[current];
        uint32_t parent = data->parent[current];
        release(data, current);
        current = sibling != jui_data_none ? deepest_first(data, sibling) : parent;
    }
    release(data, top);
}

__attribute__((noinline)) static void swap_link(JuiData *data, uint32_t old, uint32_t value) {
    uint32_t parent = data->parent[old];
    if (data->first[parent] == old) {
        data->first[parent] = value;
        return;
    }
    uint32_t before = data->first[parent];
    while (data->next[before] != old) {
        before = data->next[before];
    }
    data->next[before] = value;
}

void tree_unlink(JuiData *data, uint32_t node) {
    uint32_t parent = data->parent[node];
    if (parent == jui_data_none) {
        return;
    }
    swap_link(data, node, data->next[node]);
    if (data->kind[parent] == jui_kind_object) {
        data->count[parent]--;
    }
    data->parent[node] = jui_data_none;
    data->next[node] = jui_data_none;
}

static uint32_t insertion_point(const JuiData *data, uint32_t parent, uint32_t child) {
    bool ordered = data->kind[parent] == jui_kind_array;
    uint32_t before = jui_data_none;
    uint32_t current = data->first[parent];
    while (current != jui_data_none && (!ordered || data->slot[current] < data->slot[child])) {
        before = current;
        current = data->next[current];
    }
    return before;
}

void tree_insert(JuiData *data, uint32_t parent, uint32_t child) {
    uint32_t before = insertion_point(data, parent, child);
    if (before == jui_data_none) {
        data->next[child] = data->first[parent];
        data->first[parent] = child;
    } else {
        data->next[child] = data->next[before];
        data->next[before] = child;
    }
    data->parent[child] = parent;
    if (data->kind[parent] != jui_kind_array) {
        data->count[parent]++;
    } else if (data->slot[child] >= data->count[parent]) {
        data->count[parent] = data->slot[child] + 1;
    }
}

void tree_replace(JuiData *data, uint32_t old, uint32_t fresh) {
    uint32_t parent = data->parent[old];
    data->slot[fresh] = data->slot[old];
    if (data->kind[old] == jui_kind_string && data->kind[fresh] == jui_kind_string) {
        data->count[fresh] = data->count[old];
    }
    jui_arena_move(&data->arena, old, fresh);
    data->parent[fresh] = parent;
    data->next[fresh] = data->next[old];
    swap_link(data, old, fresh);
    data->parent[old] = jui_data_none;
    tree_free(data, old);
}
