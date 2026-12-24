#include <stddef.h>
#include <string.h>

#include "protocol/src/held.h"
#include "protocol/src/internal.h"

void surfaces_open(Protocol *protocol) {
    memset(&protocol->surfaces, 0, sizeof protocol->surfaces);
    memset(&protocol->held, 0, sizeof protocol->held);
    protocol->held.renderer_bytes = records_cap_property_bytes;
    shortage_open(protocol);
}

uint32_t surface_find(const Protocol *protocol, const ProtocolName *name) {
    const ProtocolSurfaces *surfaces = &protocol->surfaces;
    for (uint32_t slot = 0; slot < records_cap_surface; slot++) {
        bool same = surfaces->id_lengths[slot] == name->length && memcmp(surfaces->ids[slot], name->text, name->length) == 0;
        if (surfaces->active[slot] && same) {
            return slot;
        }
    }
    return RECORDS_NONE;
}

static uint32_t surface_that(const Protocol *protocol, uint32_t first, bool active) {
    const bool *slots = protocol->surfaces.active;
    const bool *found = memchr(slots + first, active, records_cap_surface - first);
    return found != NULL ? (size_t)(found - slots) & UINT32_MAX : RECORDS_NONE;
}

uint32_t surface_vacant(const Protocol *protocol) {
    return surface_that(protocol, 0, false);
}

uint32_t surface_from(const Protocol *protocol, uint32_t first) {
    return first < records_cap_surface ? surface_that(protocol, first, true) : RECORDS_NONE;
}

ProtocolText surface_id(const Protocol *protocol, uint32_t slot) {
    ProtocolText text = {protocol->surfaces.ids[slot], protocol->surfaces.id_lengths[slot]};
    return text;
}

void surface_activate(Protocol *protocol, uint32_t slot, uint32_t data_root) {
    ProtocolSurfaces *surfaces = &protocol->surfaces;
    const ProtocolMessage *message = &protocol->message;
    surfaces->active[slot] = true;
    surfaces->send_data_model[slot] = message->send_data_model;
    surfaces->catalog[slot] = message->catalog_slot;
    surfaces->data_root[slot] = data_root;
    surfaces->id_lengths[slot] = message->surface_id.length;
    memcpy(surfaces->ids[slot], message->surface_id.text, message->surface_id.length);
}

void surface_destroy(Protocol *protocol, uint32_t slot) {
    slot_free_surface(protocol, slot);
    held_keep(protocol, records_cap_component + slot, 0);
    calls_drop_surface(protocol, slot);
    if (protocol->shortage.surface == slot) {
        shortage_open(protocol);
    }
    node_free_tree(protocol, protocol->surfaces.data_root[slot]);
    protocol->surfaces.active[slot] = false;
    protocol->surfaces.data_root[slot] = 0;
    protocol->surfaces.id_lengths[slot] = 0;
}
