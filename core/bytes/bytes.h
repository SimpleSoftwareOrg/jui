#ifndef JUI_CORE_BYTES_BYTES_H
#define JUI_CORE_BYTES_BYTES_H

#include <stdint.h>

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} JuiBytes;

#endif
