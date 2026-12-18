#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static RecordsProperty read_property(const Protocol *protocol, uint32_t place) {
    RecordsProperty property;
    memcpy(&property, outbox_view(&protocol->outbox) + place, sizeof property);
    return property;
}

static uint32_t reference_kind(const Protocol *protocol, uint32_t place, const ProtocolCatalog *catalog, const CatalogType *entry) {
    if (outbox_record_kind(&protocol->outbox, place) != records_kind_property) {
        return catalog_kind_any;
    }
    ProtocolText key = record_key_text(protocol, place);
    uint32_t index = catalog_member(catalog, entry->first, entry->count, &key);
    if (index == RECORDS_NONE) {
        return catalog_kind_any;
    }
    uint32_t kind = catalog->properties[entry->first + index].kind;
    RecordsProperty property = read_property(protocol, place);
    bool single = kind == catalog_kind_component_id && property.value == records_value_string;
    bool many = (kind == catalog_kind_component_list || kind == catalog_kind_child_list) && property.value == records_value_program;
    return single || many ? kind : catalog_kind_any;
}

static uint32_t write_children(Protocol *protocol, uint32_t place, uint32_t kind, bool *converted) {
    RecordsProperty property = read_property(protocol, place);
    const uint8_t *value = outbox_view(&protocol->outbox) + place + property.text.offset;
    ProtocolText text = {value, property.text.length};
    if (kind == catalog_kind_component_id) {
        *converted = true;
        return children_single(protocol, &text);
    }
    if (!program_load(protocol, value, property.text.length)) {
        return 0;
    }
    return children_convert(protocol, converted);
}

static uint32_t convert(Protocol *protocol, uint32_t place, uint32_t kind, bool *converted) {
    ProtocolOutbox *outbox = &protocol->outbox;
    ProtocolComponent *component = &protocol->message.component;
    uint32_t length = outbox_record_length(outbox, place);
    ProtocolText key = record_key_text(protocol, place);
    if (!name_set(&protocol->message.key, &key)) {
        return 0;
    }
    uint32_t code = write_children(protocol, place, kind, converted);
    if (code != 0 || !*converted) {
        return code;
    }
    outbox_rotate(outbox, place, place + length);
    outbox->used -= length;
    component->records--;
    component->properties--;
    return 0;
}

uint32_t references_convert(Protocol *protocol) {
    const ProtocolCatalog *catalog = NULL;
    const CatalogType *entry = component_entry(protocol, component_catalog(protocol), &catalog);
    if (entry == NULL || (entry->flags & catalog_type_declared) == 0) {
        return 0;
    }
    uint32_t place = protocol->message.component.start;
    uint32_t end = protocol->outbox.used;
    uint32_t code = 0;
    while (place < end && code == 0) {
        uint32_t length = outbox_record_length(&protocol->outbox, place);
        uint32_t kind = reference_kind(protocol, place, catalog, entry);
        bool converted = false;
        code = kind == catalog_kind_any ? 0 : convert(protocol, place, kind, &converted);
        end -= converted ? length : 0;
        place += converted ? 0 : length;
    }
    return code;
}
