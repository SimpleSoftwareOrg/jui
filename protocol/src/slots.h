#ifndef JUI_PROTOCOL_SLOTS_H
#define JUI_PROTOCOL_SLOTS_H

#include "protocol/src/internal.h"

enum {
    index_mask = protocol_id_index_slots - 1,
    index_empty = 0,
    index_tombstone = UINT16_MAX
};

__attribute__((warn_unused_result)) static inline uint32_t slot_hash(uint32_t surface, const ProtocolText *text) {
    static const uint32_t fnv_offset = 2166136261u;
    return hash_text(fnv_offset ^ surface, text) & index_mask;
}
void slot_insert(Protocol *protocol, uint32_t slot);
void slot_give(Protocol *protocol, uint32_t slot);

#endif
