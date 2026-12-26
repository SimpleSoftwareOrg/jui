#ifndef JUI_PROTOCOL_HELD_H
#define JUI_PROTOCOL_HELD_H

#include <stdint.h>

#include "protocol/protocol.h"

uint32_t held_check(Protocol *protocol);
void held_apply(Protocol *protocol);

static inline void held_keep(Protocol *protocol, uint32_t index, uint32_t bytes) {
    protocol->held.bytes += bytes - protocol->held.parts[index];
    protocol->held.parts[index] = bytes & UINT16_MAX;
}

#endif
