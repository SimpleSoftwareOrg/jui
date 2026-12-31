#ifndef JUI_CORE_FRAME_STATES_H
#define JUI_CORE_FRAME_STATES_H

#include <stdbool.h>
#include <stdint.h>

enum {
    jui_hold_levels = 2,
    jui_hold_cap = 16,
    jui_item_state_cap = 256,
    jui_local_text_cap = 2,
    jui_local_text_bytes = 256
};

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t value;
} JuiItemState;

typedef struct {
    uint32_t row;
    uint32_t item;
} JuiPlace;

typedef struct {
    JuiPlace area;
    uint32_t reader;
    bool waits;
    bool again;
} JuiTried;

typedef struct {
    JuiPlace part;
    uint32_t node;
    uint32_t area;
    uint32_t key;
    uint32_t rank;
    int32_t place[jui_hold_levels];
} JuiHold;

typedef struct {
    JuiHold parts[jui_hold_cap];
    uint32_t count;
    uint32_t lines;
} JuiHolds;

typedef struct {
    uint32_t index;
    uint32_t key;
    uint32_t place;
    uint32_t mean;
} JuiAnchor;

typedef struct {
    JuiItemState items[jui_item_state_cap];
    JuiAnchor anchors[jui_item_state_cap];
    uint32_t count;
    uint32_t dropped;
} JuiItemStates;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t length;
    bool yields;
    uint8_t bytes[jui_local_text_bytes];
} JuiLocalText;

typedef struct {
    JuiLocalText texts[jui_local_text_cap];
    uint32_t count;
} JuiLocalTexts;

#endif
