#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"

static RecordsComponent read_component(const Protocol *protocol, uint32_t place) {
    RecordsComponent record;
    memcpy(&record, outbox_view(&protocol->outbox) + place, sizeof record);
    return record;
}

static ProtocolText span_text(const Protocol *protocol, uint32_t place, RecordsSpan span) {
    ProtocolText text = {outbox_view(&protocol->outbox) + place + span.offset, span.length};
    return text;
}

static uint32_t fail_type(Protocol *protocol, uint32_t code, const char *message, const ProtocolText *type) {
    answer_catalog(protocol, type);
    return protocol_fail_component(protocol, code, message, "component");
}

static uint32_t check_catalog(Protocol *protocol, uint32_t place, RecordsComponent *record) {
    if (protocol->catalogs.configured_count == 0) {
        return 0;
    }
    ProtocolText type = span_text(protocol, place, record->type_name);
    if (catalog_name(protocol, record->catalog).length == 0) {
        return fail_type(protocol, records_code_catalog_not_found, "Surface has no default catalogId", &type);
    }
    if (!catalog_usable(protocol, record->catalog)) {
        return fail_type(protocol, records_code_catalog_not_found, "Catalog not found", &type);
    }
    const ProtocolCatalog *catalog = catalog_table(protocol, record->catalog);
    record->type = catalog_type(catalog, &type);
    if (record->type != RECORDS_NONE) {
        return schema_check(protocol, place, catalog, record->type);
    }
    bool open = (catalog->flags & catalog_open_components) != 0;
    return open ? 0 : fail_type(protocol, records_code_validation_failed, "Unknown component type for the catalog", &type);
}

static uint32_t check_identity(Protocol *protocol, uint32_t place, const RecordsComponent *record) {
    ProtocolText type = span_text(protocol, place, record->type_name);
    if (record->component_id.length == 0 || record->component == RECORDS_NONE) {
        return protocol_fail_component(protocol, records_code_validation_failed, "Component is missing id", "id");
    }
    if (record->type_name.length == 0) {
        return protocol_fail_component(protocol, records_code_validation_failed, "Component is missing component", "component");
    }
    if (text_is(&type, "Surface")) {
        return protocol_fail_component(protocol, records_code_validation_failed, "Surface cannot be sent as a component", "component");
    }
    if (protocol->slots.defined_stamp[record->component] == protocol->message.transaction) {
        return protocol_fail_component(protocol, records_code_integrity_error, "Duplicate component id in one message", "id");
    }
    protocol->slots.defined_stamp[record->component] = protocol->message.transaction;
    return 0;
}

__attribute__((noinline, minsize)) void name_component(Protocol *protocol, uint32_t place) {
    ProtocolComponent *component = &protocol->message.component;
    RecordsComponent record = read_component(protocol, place);
    ProtocolText ident = span_text(protocol, place, record.component_id);
    ProtocolText type = span_text(protocol, place, record.type_name);
    component->ident.present = ident.length > 0 && name_set(&component->ident, &ident);
    component->type.present = type.length > 0 && name_set(&component->type, &type);
}

static uint32_t check_component(Protocol *protocol, uint32_t place, uint32_t surface_catalog) {
    RecordsComponent record = read_component(protocol, place);
    name_component(protocol, place);
    uint32_t code = check_identity(protocol, place, &record);
    if (code != 0) {
        return code;
    }
    record.catalog = record.catalog == RECORDS_NONE ? surface_catalog : record.catalog;
    code = check_catalog(protocol, place, &record);
    if (code == 0) {
        memcpy(outbox_bytes(&protocol->outbox) + place, &record, sizeof record);
    }
    return code;
}

static uint32_t edge_count(const Protocol *protocol, uint32_t place) {
    RecordsChildren record;
    memcpy(&record, outbox_view(&protocol->outbox) + place, sizeof record);
    return record.template != RECORDS_NONE ? 1 : record.count;
}

static uint32_t check_edges(Protocol *protocol, uint32_t edges) {
    if (!edges_room(protocol, edges)) {
        ProtocolText empty = {NULL, 0};
        return protocol_fail_at(protocol, records_code_validation_failed, "Component edge cap reached", &empty);
    }
    return 0;
}

uint32_t validate_components(Protocol *protocol, uint32_t surface_catalog) {
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t edges = 0;
    protocol->message.components = 0;
    for (uint32_t place = protocol->message.start; place < outbox->used; place += outbox_record_length(outbox, place)) {
        uint32_t kind = outbox_record_kind(outbox, place);
        if (kind == records_kind_component) {
            uint32_t code = check_component(protocol, place, surface_catalog);
            if (code != 0) {
                return code;
            }
            protocol->message.components++;
        }
        edges += kind == records_kind_children ? edge_count(protocol, place) : 0;
    }
    protocol->message.component.ident.present = false;
    uint32_t code = check_edges(protocol, edges);
    return code != 0 ? code : graph_check(protocol);
}
