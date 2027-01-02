#include "protocol/src/held.h"
#include "protocol/src/slots.h"
#include "rt/conv.h"

void slot_insert(Protocol *protocol, uint32_t slot) {
    ProtocolText text = slot_text(protocol, slot);
    uint32_t position = slot_hash(protocol->slots.surface[slot], &text);
    while (protocol->slots.index[position] != index_empty && protocol->slots.index[position] != index_tombstone) {
        position = (position + 1) & index_mask;
    }
    if (protocol->slots.index[position] == index_tombstone) {
        protocol->slots.tombstones--;
    }
    protocol->slots.index[position] = conv_low_u16(slot + 1);
}

void slot_give(Protocol *protocol, uint32_t slot) {
    held_keep(protocol, slot, 0);
    protocol->slots.surface[slot] = surface_free;
    protocol->slots.block[slot] = protocol->slots.free_head;
    protocol->slots.free_head = slot;
    protocol->slots.live--;
}
