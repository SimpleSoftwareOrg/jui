#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

typedef struct {
    const ProtocolCatalog *catalog;
    uint32_t first;
    uint32_t count;
} AllowedNames;

static const ProtocolCatalog *known_catalog(const Protocol *protocol, uint32_t slot) {
    const ProtocolGraph *graph = &protocol->graph;
    if (slot >= records_cap_component || graph->member[slot] == 0) {
        return NULL;
    }
    const ProtocolCatalog *catalog = catalog_table(protocol, graph->catalog[slot]);
    return catalog != NULL && graph->type[slot] < catalog->type_count ? catalog : NULL;
}

static ProtocolText type_name(const Protocol *protocol, uint32_t slot) {
    ProtocolText text = {NULL, 0};
    const ProtocolCatalog *catalog = known_catalog(protocol, slot);
    if (catalog != NULL) {
        text = catalog_text(catalog, catalog->types[protocol->graph.type[slot]].name);
    }
    return text;
}

static AllowedNames allowed(const Protocol *protocol, uint32_t slot, bool parents) {
    AllowedNames names = {known_catalog(protocol, slot), 0, 0};
    if (names.catalog != NULL) {
        const CatalogType *entry = &names.catalog->types[protocol->graph.type[slot]];
        names.first = parents ? entry->parents : entry->children;
        names.count = parents ? entry->parent_count : entry->child_count;
    }
    return names;
}

static bool listed(const AllowedNames *names, const ProtocolText *name) {
    return catalog_listed(names->catalog, names->first, names->count, name);
}

static ProtocolPlace component_place(const Protocol *protocol, uint32_t slot) {
    uint32_t batch = protocol->graph.batch[slot];
    ProtocolPlace place = {batch == UINT16_MAX ? RECORDS_NONE : batch, slot_text(protocol, slot), {NULL, 0}, RECORDS_NONE};
    return place;
}

static bool owner_refused(const Protocol *protocol, uint32_t owner, uint32_t slot, const AllowedNames *names) {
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
    AllowedNames names = allowed(protocol, slot, true);
    ProtocolText surface = {(const uint8_t *)"Surface", text_size("Surface")};
    if (names.count == 0) {
        return 0;
    }
    bool refused = slot == graph->root && !listed(&names, &surface);
    for (uint32_t owner = 0; !refused && owner < protocol->slots.high_water; owner++) {
        refused = graph->member[owner] != 0 && owner_refused(protocol, owner, slot, &names);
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
    AllowedNames names = allowed(protocol, slot, false);
    for (uint32_t i = 0; names.count > 0 && i < graph->count[slot]; i++) {
        ProtocolText type = type_name(protocol, graph->targets[graph->first[slot] + i]);
        if (type.length > 0 && !listed(&names, &type)) {
            return fail_child(protocol, slot, i);
        }
    }
    return 0;
}

static bool catalog_declares(const ProtocolCatalog *catalog) {
    for (uint32_t i = 0; i < catalog->type_count; i++) {
        if (catalog->types[i].parent_count > 0 || catalog->types[i].child_count > 0) {
            return true;
        }
    }
    return false;
}

static bool declared(const Protocol *protocol) {
    const ProtocolCatalogs *catalogs = &protocol->catalogs;
    for (uint32_t i = 0; i < catalogs->configured_count; i++) {
        if (catalog_declares(catalogs->configured[i])) {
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
