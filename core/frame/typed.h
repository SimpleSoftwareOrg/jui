#ifndef JUI_CORE_FRAME_TYPED_H
#define JUI_CORE_FRAME_TYPED_H

#include <stdbool.h>
#include <stdint.h>

enum {
    jui_typed_fields = 8,
    jui_typed_over = 32,
    jui_typed_path = 80,
    jui_typed_us = 3000000,
    jui_typed_told_us = 30000000
};

typedef struct {
    uint64_t time;
    uint32_t name;
    uint32_t surface;
    uint32_t before;
    uint32_t newest;
    uint32_t saved;
    uint32_t length;
    bool masked;
    uint8_t path[jui_typed_path];
    bool chosen;
} JuiTypedField;

typedef struct {
    uint32_t over[jui_typed_over];
    uint32_t next;
    uint32_t opened;
    bool told;
    bool stale;
    JuiTypedField fields[jui_typed_fields];
} JuiTyped;

#endif
