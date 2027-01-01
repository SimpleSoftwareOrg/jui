#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"
#include "rt/conv.h"

static uint32_t live_run(const Protocol *protocol, uint32_t edge) {
    uint32_t owner = protocol->edges.owner[edge];
    const ProtocolSlots *slots = &protocol->slots;
    bool live = slots->surface[owner] < records_cap_surface && slots->defined[owner] != 0;
    return live && slots->first_edge[owner] == edge ? slots->edge_count[owner] : 0;
}

static void compact(Protocol *protocol) {
    ProtocolEdges *edges = &protocol->edges;
    uint32_t write = 0;
    for (uint32_t read = 0; read < edges->used;) {
        uint32_t run = live_run(protocol, read);
        if (run == 0) {
            read++;
            continue;
        }
        protocol->slots.first_edge[edges->owner[read]] = conv_low_u16(write);
        memmove(&edges->owner[write], &edges->owner[read], run * sizeof edges->owner[0]);
        memmove(&edges->target[write], &edges->target[read], run * sizeof edges->target[0]);
        read += run;
        write += run;
    }
    edges->used = write;
}

__attribute__((minsize)) bool edges_room(Protocol *protocol, uint32_t needed) {
    if (needed <= protocol_edge_cap - protocol->edges.used) {
        return true;
    }
    compact(protocol);
    return needed <= protocol_edge_cap - protocol->edges.used;
}

void edges_add(Protocol *protocol, uint32_t slot, uint32_t target) {
    ProtocolEdges *edges = &protocol->edges;
    if (edges->used >= protocol_edge_cap) {
        return;
    }
    edges->owner[edges->used] = conv_low_u16(slot);
    edges->target[edges->used] = conv_low_u16(target);
    edges->used++;
    protocol->slots.edge_count[slot]++;
}
