#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static RecordsProperty read_property(const Protocol *protocol, uint32_t place) {
    RecordsProperty property;
    memcpy(&property, outbox_view(&protocol->outbox) + place, sizeof property);
    return property;
}

static bool takes_value(const Protocol *protocol, uint32_t place, uint32_t kind) {
    RecordsProperty property = read_property(protocol, place);
    bool single = kind == catalog_kind_component_id && property.value == records_value_string;
    bool many = (kind == catalog_kind_component_list || kind == catalog_kind_child_list) && property.value == records_value_program;
    return single || many;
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

static uint32_t references_of(Protocol *protocol, uint32_t place, const CatalogScope *scope, bool *converted) {
    ProtocolText key = record_key_text(protocol, place);
    uint32_t kind = location_is_nested(&key) ? catalog_kind_any : location_kind(scope, &key);
    if (kind != catalog_kind_any) {
        bool named = takes_value(protocol, place, kind) && name_set(&protocol->message.key, &key);
        return named ? write_children(protocol, place, kind, converted) : 0;
    }
    uint32_t index = catalog_member(scope->catalog, scope->entry->first, scope->entry->count, &key);
    return index != RECORDS_NONE && location_nested(scope, index) ? references_nested(protocol, place, scope, index) : 0;
}

static void drop_property(Protocol *protocol, uint32_t place, uint32_t length) {
    ProtocolOutbox *outbox = &protocol->outbox;
    outbox_rotate(outbox, place, place + length);
    outbox->used -= length;
    protocol->message.component.records--;
    protocol->message.component.properties--;
}

static uint32_t convert_record(Protocol *protocol, const CatalogScope *scope, uint32_t *place) {
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t length = outbox_record_length(outbox, *place);
    uint32_t before = outbox->used;
    bool converted = false;
    bool property = outbox_record_kind(outbox, *place) == records_kind_property;
    uint32_t code = property ? references_of(protocol, *place, scope, &converted) : 0;
    uint32_t added = outbox->used - before;
    if (code == 0 && added > 0) {
        outbox_rotate(outbox, *place + length, before);
    }
    if (code == 0 && converted) {
        drop_property(protocol, *place, length);
    }
    *place += added + (converted ? 0 : length);
    return code;
}

uint32_t references_convert(Protocol *protocol) {
    CatalogScope scope = {NULL, NULL};
    scope.entry = component_entry(protocol, component_catalog(protocol), &scope.catalog);
    if (scope.entry == NULL || (scope.entry->flags & catalog_type_declared) == 0) {
        return 0;
    }
    uint32_t place = protocol->message.component.start;
    uint32_t code = 0;
    while (place < protocol->outbox.used && code == 0) {
        code = convert_record(protocol, &scope, &place);
    }
    return code;
}
