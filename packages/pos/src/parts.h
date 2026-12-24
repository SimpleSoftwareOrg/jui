#ifndef JUI_PACKAGES_POS_SRC_PARTS_H
#define JUI_PACKAGES_POS_SRC_PARTS_H

#include <stdbool.h>

#include "catalog.h"
#include "packages/pos/pos.h"

enum {
    pos_halves = 2,
    pos_tile_width = 120,
    pos_line_width = 320,
    pos_icon_add = 1,
    pos_icon_back = 2,
    pos_icon_check = 8,
    pos_icon_count = 59
};

uint32_t pos_less(uint32_t first, uint32_t second);
uint32_t pos_more(uint32_t first, uint32_t second);
uint32_t pos_centered(uint32_t outer, uint32_t inner);
uint32_t pos_fill(SdkSize max, uint32_t fallback);
uint32_t pos_states(SdkNode node);
void pos_put_text(const char *text);
void pos_put_slot(SdkNode node, uint32_t slot);
void pos_put_number(uint32_t value);
bool pos_activates(uint32_t kind, uint32_t argument);

SdkSize pos_keypad_measure(SdkNode node, SdkSize max);
void pos_keypad_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t pos_keypad_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize pos_grid_measure(SdkNode node, SdkSize max);
void pos_grid_constrain(SdkNode node, SdkSize max);
void pos_grid_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize pos_tile_measure(SdkNode node, SdkSize max);
void pos_tile_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t pos_tile_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize pos_line_measure(SdkNode node, SdkSize max);
void pos_line_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t pos_line_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif
