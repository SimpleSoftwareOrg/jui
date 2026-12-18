#ifndef JUI_TABLES_H
#define JUI_TABLES_H

#include "jui_store.h"

int store_property_is_live(const struct jui_store *store, uint16_t property);

uint16_t component_allocate(struct jui_store *store);
void component_release(struct jui_store *store, uint16_t row);
uint16_t component_find(const struct jui_store *store, uint8_t surface, uint16_t id);
int component_index_insert(struct jui_store *store, uint16_t row);
void component_index_remove(struct jui_store *store, uint16_t row);
uint16_t component_find_property(const struct jui_store *store, uint16_t row, uint16_t key);

uint16_t property_append(struct jui_store *store, uint16_t row, uint16_t key);
void properties_commit(struct jui_store *store);
void properties_rollback(struct jui_store *store);

uint16_t edge_append(struct jui_store *store, uint16_t row, uint16_t target, uint8_t role);
void edges_commit(struct jui_store *store);
void edges_rollback(struct jui_store *store);

uint8_t surface_find(const struct jui_store *store, uint16_t id);
uint8_t surface_allocate(struct jui_store *store);

#endif
