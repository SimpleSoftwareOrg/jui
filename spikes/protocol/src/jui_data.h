#ifndef JUI_DATA_H
#define JUI_DATA_H

#include "jui_store.h"

uint16_t node_allocate(struct jui_store *store, uint8_t kind);
void node_append_child(struct jui_store *store, uint16_t parent, uint16_t child);
void node_free_tree(struct jui_store *store, uint16_t root);
uint16_t node_find_member(const struct jui_store *store, uint16_t object, const char *key, uint32_t length);
void node_unlink(struct jui_store *store, uint16_t child);
uint16_t node_free_count(const struct jui_store *store);

enum jui_code data_get(struct jui_store *store, uint16_t root, const char *path, uint32_t length, uint16_t *node);
enum jui_code data_set(struct jui_store *store, uint16_t *root, const char *path, uint32_t length, uint16_t value);

#endif
