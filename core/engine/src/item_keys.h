#ifndef JUI_CORE_ENGINE_SRC_ITEM_KEYS_H
#define JUI_CORE_ENGINE_SRC_ITEM_KEYS_H

#include "parts.h"

typedef struct {
    uint32_t row;
    uint32_t list;
    uint32_t base;
    uint32_t count;
} ItemSource;

typedef struct {
    uint32_t first;
    uint32_t end;
    uint32_t key[jui_list_window];
} ItemWindow;

ItemSource item_source(const JuiEngine *engine, uint32_t node, uint32_t template_slot, JuiBytes path);
void item_window(const JuiEngine *engine, const ItemSource *source, ItemWindow *window);
uint32_t item_key(const JuiEngine *engine, const ItemSource *source, uint32_t index);
uint32_t item_found(const JuiEngine *engine, const ItemSource *source, uint32_t index, uint32_t key);
uint32_t anchor_start(JuiEngine *engine, uint32_t node, uint32_t count, uint32_t found);
uint32_t anchor_key(const JuiEngine *engine, uint32_t node);
uint32_t item_focused(JuiEngine *engine, uint32_t node, const ItemSource *source);

#endif
