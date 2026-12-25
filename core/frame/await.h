#ifndef JUI_CORE_FRAME_AWAIT_H
#define JUI_CORE_FRAME_AWAIT_H

#include <stdint.h>

enum {
    jui_await_cap = 8,
    jui_await_path_bytes = 64
};

typedef struct {
    uint32_t since;
    uint32_t component;
    uint32_t item;
    uint8_t length;
    uint8_t flags;
    uint8_t path[jui_await_path_bytes];
} JuiAwait;

typedef struct {
    JuiAwait entries[jui_await_cap];
    uint32_t count;
    uint32_t sent_node;
} JuiAwaits;

#endif
