#ifndef JUI_CORE_FRAME_CALLS_H
#define JUI_CORE_FRAME_CALLS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"

enum {
    jui_save_bytes = 8192,
    jui_save_name_bytes = 128,
    jui_route_bytes = 256
};

typedef enum {
    jui_request_copy = 1,
    jui_request_paste = 2,
    jui_request_save = 4,
    jui_request_route = 8
} JuiRequest;

typedef enum {
    jui_save_begun = 1,
    jui_save_ended = 2
} JuiSaveFlag;

typedef struct {
    uint8_t bytes[jui_save_bytes];
    uint8_t name[jui_save_name_bytes];
    uint32_t length;
    uint32_t name_length;
    uint32_t mime;
    uint32_t flags;
    bool open;
} JuiSave;

typedef struct {
    uint8_t text[jui_route_bytes];
    uint32_t length;
    uint32_t how;
    uint32_t row;
} JuiRouteState;

typedef struct {
    JuiSave save;
    JuiRouteState route;
} JuiHostCalls;

typedef struct {
    uint32_t flags;
    uint32_t mime;
    JuiBytes name;
    JuiBytes bytes;
} JuiSaveChunk;

typedef struct {
    uint32_t how;
    JuiBytes text;
} JuiRouteChange;

#endif
