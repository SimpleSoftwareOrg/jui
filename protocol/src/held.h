#ifndef JUI_PROTOCOL_HELD_H
#define JUI_PROTOCOL_HELD_H

#include <stdint.h>

#include "protocol/protocol.h"
#include "rt/conv.h"

__attribute__((warn_unused_result)) uint32_t held_check(Protocol *protocol);
void held_apply(Protocol *protocol);

static inline void held_keep(Protocol *protocol, uint32_t index, uint32_t bytes) {
    protocol->held.bytes += bytes - protocol->held.parts[index];
    protocol->held.parts[index] = conv_at_most_u16(bytes);
}

#endif
