#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

void edges_open(Protocol *protocol) {
    protocol->edges.used = 0;
}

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
        protocol->slots.first_edge[edges->owner[read]] = write & UINT16_MAX;
        memmove(&edges->owner[write], &edges->owner[read], run * sizeof edges->owner[0]);
        memmove(&edges->target[write], &edges->target[read], run * sizeof edges->target[0]);
        read += run;
        write += run;
    }
    edges->used = write;
}

bool edges_room(Protocol *protocol, uint32_t needed) {
    if (needed <= protocol_edge_cap - protocol->edges.used) {
        return true;
    }
    compact(protocol);
    return needed <= protocol_edge_cap - protocol->edges.used;
}

void edges_begin(Protocol *protocol, uint32_t slot) {
    protocol->slots.first_edge[slot] = protocol->edges.used & UINT16_MAX;
    protocol->slots.edge_count[slot] = 0;
}

void edges_add(Protocol *protocol, uint32_t slot, uint32_t target) {
    ProtocolEdges *edges = &protocol->edges;
    if (edges->used >= protocol_edge_cap) {
        return;
    }
    edges->owner[edges->used] = slot & UINT16_MAX;
    edges->target[edges->used] = target & UINT16_MAX;
    edges->used++;
    protocol->slots.edge_count[slot]++;
}
