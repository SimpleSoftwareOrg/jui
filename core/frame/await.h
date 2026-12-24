#ifndef JUI_CORE_FRAME_AWAIT_H
#define JUI_CORE_FRAME_AWAIT_H

#include <stdint.h>

enum {
    jui_await_cap = 8,
    jui_await_path_bytes = 64,
};

typedef struct {
    uint32_t since;
    uint32_t row;
    uint32_t item;
    uint32_t surface;
    uint32_t length;
    uint32_t started;
    uint32_t written;
    uint8_t path[jui_await_path_bytes];
} JuiAwait;

typedef struct {
    JuiAwait entries[jui_await_cap];
    uint32_t count;
    uint32_t reserved;
} JuiAwaits;

#endif
