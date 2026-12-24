#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"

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

static bool refuses(const Protocol *protocol, uint32_t slot, const ProtocolText *parent) {
    AllowedNames names = allowed(protocol, slot, true);
    return names.count > 0 && !listed(&names, parent);
}

static uint32_t lowest_under(Protocol *protocol, uint32_t owner, uint32_t lowest) {
    ProtocolGraph *graph = &protocol->graph;
    ProtocolText type = type_name(protocol, owner);
    for (uint32_t i = 0; i < graph->count[owner]; i++) {
        uint32_t slot = graph->targets[graph->first[owner] + i];
        graph->looked_at++;
        lowest = slot < lowest && refuses(protocol, slot, &type) ? slot : lowest;
    }
    return lowest;
}

static uint32_t refused_slot(Protocol *protocol) {
    const ProtocolGraph *graph = &protocol->graph;
    ProtocolText surface = {(const uint8_t *)"Surface", text_size("Surface")};
    uint32_t lowest = protocol->slots.high_water;
    if (graph->root < lowest && refuses(protocol, graph->root, &surface)) {
        lowest = graph->root;
    }
    for (uint32_t owner = 0; owner < protocol->slots.high_water; owner++) {
        lowest = graph->member[owner] != 0 ? lowest_under(protocol, owner, lowest) : lowest;
    }
    return lowest;
}

static uint32_t fail_parent(Protocol *protocol, uint32_t slot) {
    ProtocolPlace place = graph_component_place(protocol, slot);
    return protocol_fail_place(protocol, records_code_unallowed_parent, "Component cannot be placed under this parent", &place);
}

static uint32_t fail_child(Protocol *protocol, uint32_t slot, uint32_t edge) {
    ProtocolPlace place = graph_edge_place(protocol, slot, edge);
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
    protocol->graph.looked_at = 0;
    uint32_t refused = active ? refused_slot(protocol) : 0;
    for (uint32_t slot = 0; code == 0 && active && slot < protocol->slots.high_water; slot++) {
        if (protocol->graph.member[slot] != 0) {
            code = slot == refused ? fail_parent(protocol, slot) : check_children(protocol, slot);
        }
    }
    return code;
}

static bool gives_room(const Protocol *protocol, uint32_t owner) {
    const ProtocolCatalog *catalog = known_catalog(protocol, owner);
    if (catalog == NULL || (catalog->flags & catalog_package_layout) != 0) {
        return true;
    }
    ProtocolText type = catalog_text(catalog, catalog->types[protocol->graph.type[owner]].name);
    return text_is(&type, "Row") || text_is(&type, "Column");
}

static void look_under(Protocol *protocol, uint32_t owner) {
    static const uint8_t weight[] = {'w', 'e', 'i', 'g', 'h', 't'};
    const ProtocolGraph *graph = &protocol->graph;
    for (uint32_t i = 0; i < graph->count[owner]; i++) {
        uint32_t slot = graph->targets[graph->first[owner] + i];
        ProtocolText name = slot_text(protocol, slot);
        if (protocol->slots.weighted[slot] && !already_told(protocol, hash_text(weight[0], &name))) {
            ProtocolPlace place = graph_component_place(protocol, slot);
            place.key = (ProtocolText){weight, sizeof weight};
            protocol_tell_place(protocol, "\"weight\" counts only directly in a Row or Column", &place);
        }
    }
}

void weights_look(Protocol *protocol) {
    uint32_t slots = protocol->message.components != 0 ? protocol->slots.high_water : 0;
    for (uint32_t owner = 0; owner < slots; owner++) {
        if (protocol->graph.member[owner] != 0 && !gives_room(protocol, owner)) {
            look_under(protocol, owner);
        }
    }
}
