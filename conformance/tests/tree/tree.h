#ifndef JUI_CONFORMANCE_TESTS_TREE_TREE_H
#define JUI_CONFORMANCE_TESTS_TREE_TREE_H

#include <stdbool.h>
#include <stdint.h>

#include "protocol/json/json.h"

enum {
    vtree_node_cap = 65536,
    vtree_text_bytes = 2097152
};

enum {
    vtree_free = 0,
    vtree_null = 1,
    vtree_true = 2,
    vtree_false = 3,
    vtree_number = 4,
    vtree_string = 5,
    vtree_object = 6,
    vtree_array = 7,
    vtree_slot = 8
};

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} VText;

typedef struct {
    uint8_t kind[vtree_node_cap];
    uint32_t parent[vtree_node_cap];
    uint32_t first[vtree_node_cap];
    uint32_t last[vtree_node_cap];
    uint32_t next[vtree_node_cap];
    uint32_t prev[vtree_node_cap];
    uint32_t count[vtree_node_cap];
    uint32_t mate[vtree_node_cap];
    uint32_t key_start[vtree_node_cap];
    uint32_t key_length[vtree_node_cap];
    uint32_t text_start[vtree_node_cap];
    uint32_t text_length[vtree_node_cap];
    double number[vtree_node_cap];
    uint32_t free_head;
    uint32_t high_water;
    uint32_t text_used;
    uint32_t cursor;
    uint32_t root;
    uint32_t key_start_pending;
    uint32_t key_length_pending;
    bool failed;
    bool broken;
    uint8_t text[vtree_text_bytes];
    JsonTokenizer tokenizer;
} VTree;

void vtree_open(VTree *tree);
__attribute__((warn_unused_result)) uint32_t vtree_add(VTree *tree, uint32_t kind);
__attribute__((warn_unused_result)) uint32_t vtree_add_text(VTree *tree, uint32_t kind, VText text);
__attribute__((warn_unused_result)) uint32_t vtree_add_number(VTree *tree, double number);
void vtree_set_key(VTree *tree, uint32_t node, VText key);
__attribute__((warn_unused_result)) VText vtree_key(const VTree *tree, uint32_t node);
__attribute__((warn_unused_result)) VText vtree_text(const VTree *tree, uint32_t node);
__attribute__((warn_unused_result)) VText vtree_cstring(const char *text);
__attribute__((warn_unused_result)) bool vtree_same_text(VText left, VText right);
void vtree_append(VTree *tree, uint32_t parent, uint32_t child);
void vtree_put(VTree *tree, uint32_t object, uint32_t child);
void vtree_detach(VTree *tree, uint32_t node);
void vtree_release(VTree *tree, uint32_t root);
void vtree_replace(VTree *tree, uint32_t old_node, uint32_t new_node);
__attribute__((warn_unused_result)) uint32_t vtree_member(const VTree *tree, uint32_t object, VText key);
__attribute__((warn_unused_result)) uint32_t vtree_item(const VTree *tree, uint32_t array, uint32_t index);
__attribute__((warn_unused_result)) uint32_t vtree_copy(VTree *tree, uint32_t root);
__attribute__((warn_unused_result)) bool vtree_equal(VTree *tree, uint32_t left, uint32_t right);
__attribute__((warn_unused_result)) uint32_t vtree_parse(VTree *tree, const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) double vtree_parse_number(VText text);

#endif
