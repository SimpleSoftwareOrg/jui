#ifndef JUI_CORE_FRAME_HISTORY_H
#define JUI_CORE_FRAME_HISTORY_H

#include <stdint.h>

enum {
    jui_history_cap = 64,
    jui_history_bytes = 12288,
    jui_history_can_undo = 1,
    jui_history_can_redo = 2,
};

typedef enum {
    jui_change_other,
    jui_change_typing,
    jui_change_erasing,
    jui_change_composing,
    jui_change_pasting
} JuiChangeKind;

typedef struct {
    uint32_t start;
    uint32_t before;
    uint32_t after;
    uint32_t kind;
    uint32_t cause;
} JuiChange;

typedef struct {
    JuiChange changes[jui_history_cap];
    uint32_t count;
    uint32_t done;
    uint32_t used;
    uint32_t surface;
    uint32_t caret;
    uint32_t kind;
    uint32_t hint;
    uint32_t hint_caret;
    _Alignas(8) uint8_t bytes[jui_history_bytes];
} JuiHistory;

#endif
