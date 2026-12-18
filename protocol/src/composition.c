#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static const ProtocolCatalog *known_catalog(const Protocol *protocol, uint32_t slot) {
    const ProtocolGraph *graph = &protocol->graph;
    if (slot >= records_cap_component || graph->member[slot] == 0 || !catalog_configured(protocol, graph->catalog[slot])) {
        return NULL;
    }
    const ProtocolCatalog *catalog = &protocol->catalogs.configured[graph->catalog[slot]];
    return graph->type[slot] < catalog->component_count ? catalog : NULL;
}

static ProtocolText type_name(const Protocol *protocol, uint32_t slot) {
    ProtocolText text = {NULL, 0};
    const ProtocolCatalog *catalog = known_catalog(protocol, slot);
    if (catalog != NULL) {
        const char *name = catalog->component_names[protocol->graph.type[slot]];
        text.bytes = (const uint8_t *)name;
        text.length = text_size(name);
    }
    return text;
}

static const char *const *allowed(const Protocol *protocol, uint32_t slot, bool parents) {
    const ProtocolCatalog *catalog = known_catalog(protocol, slot);
    const char *const *const *table = NULL;
    if (catalog != NULL) {
        table = parents ? catalog->allowed_parents : catalog->allowed_children;
    }
    const char *const *names = table == NULL ? NULL : table[protocol->graph.type[slot]];
    return names != NULL && names[0] != NULL ? names : NULL;
}

static bool listed(const char *const *names, const ProtocolText *name) {
    for (uint32_t i = 0; names[i] != NULL; i++) {
        if (text_is(name, names[i])) {
            return true;
        }
    }
    return false;
}

static ProtocolPlace component_place(const Protocol *protocol, uint32_t slot) {
    uint32_t batch = protocol->graph.batch[slot];
    ProtocolPlace place = {batch == UINT16_MAX ? RECORDS_NONE : batch, slot_text(protocol, slot), {NULL, 0}, RECORDS_NONE};
    return place;
}

static bool owner_refused(const Protocol *protocol, uint32_t owner, uint32_t slot, const char *const *names) {
    const ProtocolGraph *graph = &protocol->graph;
    ProtocolText type = type_name(protocol, owner);
    for (uint32_t i = 0; i < graph->count[owner]; i++) {
        if (graph->targets[graph->first[owner] + i] == slot) {
            return !listed(names, &type);
        }
    }
    return false;
}

static uint32_t check_parents(Protocol *protocol, uint32_t slot) {
    const ProtocolGraph *graph = &protocol->graph;
    const char *const *names = allowed(protocol, slot, true);
    ProtocolText surface = {(const uint8_t *)"Surface", text_size("Surface")};
    if (names == NULL) {
        return 0;
    }
    bool refused = slot == graph->root && !listed(names, &surface);
    for (uint32_t owner = 0; !refused && owner < protocol->slots.high_water; owner++) {
        refused = graph->member[owner] != 0 && owner_refused(protocol, owner, slot, names);
    }
    ProtocolPlace place = component_place(protocol, slot);
    return refused ? protocol_fail_place(protocol, records_code_unallowed_parent, "Component cannot be placed under this parent", &place) : 0;
}

static void name_edge(const Protocol *protocol, uint32_t cursor, uint32_t item, ProtocolPlace *where) {
    RecordsChildren children;
    const uint8_t *record = outbox_view(&protocol->outbox) + cursor;
    memcpy(&children, record, sizeof children);
    where->key.bytes = record + children.key_name.offset;
    where->key.length = children.key_name.length;
    bool single = children.template != RECORDS_NONE || text_is(&where->key, "child");
    where->item = single ? RECORDS_NONE : item;
}

static uint32_t edges_of(const Protocol *protocol, uint32_t cursor) {
    RecordsChildren children;
    memcpy(&children, outbox_view(&protocol->outbox) + cursor, sizeof children);
    return children.template != RECORDS_NONE ? 1 : children.count;
}

static void locate_edge(const Protocol *protocol, uint32_t place, uint32_t edge, ProtocolPlace *where) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t seen = 0;
    uint32_t cursor = place + outbox_record_length(outbox, place);
    for (; cursor < outbox->used && outbox_record_kind(outbox, cursor) != records_kind_component; cursor += outbox_record_length(outbox, cursor)) {
        uint32_t span = outbox_record_kind(outbox, cursor) == records_kind_children ? edges_of(protocol, cursor) : 0;
        if (edge < seen + span) {
            name_edge(protocol, cursor, edge - seen, where);
            return;
        }
        seen += span;
    }
}

static uint32_t fail_child(Protocol *protocol, uint32_t slot, uint32_t edge) {
    ProtocolPlace place = component_place(protocol, slot);
    if (protocol->graph.place[slot] != RECORDS_NONE) {
        locate_edge(protocol, protocol->graph.place[slot], edge, &place);
    }
    return protocol_fail_place(protocol, records_code_unallowed_child, "Container cannot contain this child", &place);
}

static uint32_t check_children(Protocol *protocol, uint32_t slot) {
    const ProtocolGraph *graph = &protocol->graph;
    const char *const *names = allowed(protocol, slot, false);
    for (uint32_t i = 0; names != NULL && i < graph->count[slot]; i++) {
        ProtocolText type = type_name(protocol, graph->targets[graph->first[slot] + i]);
        if (type.length > 0 && !listed(names, &type)) {
            return fail_child(protocol, slot, i);
        }
    }
    return 0;
}

static bool declared(const Protocol *protocol) {
    const ProtocolCatalogs *catalogs = &protocol->catalogs;
    for (uint32_t i = 0; i < catalogs->configured_count; i++) {
        if (catalogs->configured[i].allowed_parents != NULL || catalogs->configured[i].allowed_children != NULL) {
            return true;
        }
    }
    return false;
}

uint32_t composition_check(Protocol *protocol) {
    uint32_t code = 0;
    bool active = declared(protocol);
    for (uint32_t slot = 0; code == 0 && active && slot < protocol->slots.high_water; slot++) {
        if (protocol->graph.member[slot] != 0) {
            code = check_parents(protocol, slot);
            code = code != 0 ? code : check_children(protocol, slot);
        }
    }
    return code;
}
