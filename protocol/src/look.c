#include "protocol/src/look.h"

#include <stddef.h>

static bool gives_room(const Protocol *protocol, uint32_t slot) {
    const ProtocolSlots *slots = &protocol->slots;
    const ProtocolCatalog *catalog = catalog_table(protocol, slots->catalog[slot]);
    if (catalog == NULL || slots->type[slot] >= catalog->type_count || (catalog->flags & catalog_package_layout) != 0) {
        return true;
    }
    ProtocolText type = catalog_text(catalog, catalog->types[slots->type[slot]].name);
    return text_is(&type, "Row") || text_is(&type, "Column");
}

static void tell(Protocol *protocol, uint32_t slot, uint32_t child) {
    enum { room = 1024 };
    ProtocolText owner = slot_text(protocol, slot);
    ProtocolText name = slot_text(protocol, child);
    ProtocolText surface = surface_id(protocol, protocol->slots.surface[slot]);
    if (told_before(protocol, hash_text(hash_text(0, &owner), &name))) {
        return;
    }
    ProtocolWriter writer = {(uint8_t *)protocol->scratch, room, 0, false};
    writer_raw(&writer, owner.bytes, owner.length);
    writer_text(&writer, ": child \"");
    writer_raw(&writer, name.bytes, name.length);
    writer_text(&writer, "\" has a weight, which counts only directly in a Row or Column");
    ProtocolError error = {records_code_integrity_error, &surface, {NULL, 0}, {writer.bytes, writer.used}};
    protocol->errors += json_error_text(protocol, &error) ? 1 : 0;
}

void look_weights(Protocol *protocol) {
    const ProtocolSlots *slots = &protocol->slots;
    for (uint32_t slot = 0; slot < slots->high_water; slot++) {
        for (uint32_t i = 0; slots->defined[slot] != 0 && i < slots->edge_count[slot]; i++) {
            uint32_t child = protocol->edges.target[slots->first_edge[slot] + i];
            if (slots->defined[child] != 0 && slots->weighted[child] && !gives_room(protocol, slot)) {
                tell(protocol, slot, child);
            }
        }
    }
}
