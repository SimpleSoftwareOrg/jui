#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

ProtocolPlace graph_component_place(const Protocol *protocol, uint32_t slot) {
    uint32_t batch = protocol->graph.batch[slot];
    ProtocolPlace place = {batch == UINT16_MAX ? RECORDS_NONE : batch, slot_text(protocol, slot), {NULL, 0}, RECORDS_NONE};
    return place;
}

static RecordsChildren read_children(const Protocol *protocol, uint32_t cursor) {
    RecordsChildren children;
    memcpy(&children, outbox_view(&protocol->outbox) + cursor, sizeof children);
    return children;
}

static bool single_edge(const Protocol *protocol, uint32_t slot, const RecordsChildren *children, const ProtocolText *key) {
    const ProtocolCatalog *catalog = catalog_table(protocol, protocol->graph.catalog[slot]);
    uint32_t type = protocol->graph.type[slot];
    uint32_t kind = catalog_kind_any;
    if (children->template != RECORDS_NONE) {
        return true;
    }
    if (catalog != NULL && type < catalog->type_count) {
        CatalogScope scope = {catalog, &catalog->types[type]};
        kind = location_kind(&scope, key);
    }
    return kind == catalog_kind_component_id || (kind == catalog_kind_any && text_is(key, "child"));
}

static void name_edge(const Protocol *protocol, uint32_t slot, uint32_t cursor, ProtocolPlace *where) {
    RecordsChildren children = read_children(protocol, cursor);
    const uint8_t *record = outbox_view(&protocol->outbox) + cursor;
    where->key.bytes = record + children.key_name.offset;
    where->key.length = children.key_name.length;
    where->item = single_edge(protocol, slot, &children, &where->key) ? RECORDS_NONE : where->item;
}

static uint32_t edges_of(const Protocol *protocol, uint32_t cursor) {
    RecordsChildren children = read_children(protocol, cursor);
    return children.template != RECORDS_NONE ? 1 : children.count;
}

__attribute__((minsize)) ProtocolPlace graph_edge_place(const Protocol *protocol, uint32_t slot, uint32_t edge) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    ProtocolPlace where = graph_component_place(protocol, slot);
    uint32_t place = protocol->graph.place[slot];
    uint32_t seen = 0;
    uint32_t cursor = place == RECORDS_NONE ? outbox->used : place + outbox_record_length(outbox, place);
    for (; cursor < outbox->used && outbox_record_kind(outbox, cursor) != records_kind_component; cursor += outbox_record_length(outbox, cursor)) {
        uint32_t span = outbox_record_kind(outbox, cursor) == records_kind_children ? edges_of(protocol, cursor) : 0;
        if (edge < seen + span) {
            where.item = edge - seen;
            name_edge(protocol, slot, cursor, &where);
            return where;
        }
        seen += span;
    }
    return where;
}
