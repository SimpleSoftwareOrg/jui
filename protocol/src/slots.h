#ifndef JUI_PROTOCOL_SLOTS_H
#define JUI_PROTOCOL_SLOTS_H

#include "protocol/src/internal.h"

enum {
    index_mask = protocol_id_index_slots - 1,
    index_empty = 0,
    index_tombstone = UINT16_MAX
};

uint32_t slot_hash(uint32_t surface, const ProtocolText *text);
void slot_insert(Protocol *protocol, uint32_t slot);
void slot_give(Protocol *protocol, uint32_t slot);

#endif
