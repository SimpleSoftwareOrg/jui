#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { weight_slot = 7 };

static bool has_surface(uint32_t kind) {
    return kind == records_kind_surface_create || kind == records_kind_surface_delete || kind == records_kind_component ||
           kind == records_kind_property || kind == records_kind_children || kind == records_kind_data_write ||
           kind == records_kind_data_delete || kind == records_kind_surface_metadata || kind == records_kind_log_append;
}

static bool has_component(uint32_t kind) {
    return kind == records_kind_component || kind == records_kind_property || kind == records_kind_children || kind == records_kind_log_append;
}

static void patch_word(uint8_t *record, size_t offset, uint32_t value) {
    memcpy(record + offset, &value, sizeof value);
}

static uint32_t read_word(const uint8_t *record, size_t offset) {
    uint32_t value = 0;
    memcpy(&value, record + offset, sizeof value);
    return value;
}

static void patch_children(Protocol *protocol, uint8_t *record) {
    RecordsChildren children;
    memcpy(&children, record, sizeof children);
    if (children.template != RECORDS_NONE) {
        patch_word(record, offsetof(RecordsChildren, template), slot_final(protocol, children.template));
    }
    for (uint32_t i = 0; i < children.count; i++) {
        size_t offset = children.list.offset + i * sizeof(uint32_t);
        patch_word(record, offset, slot_final(protocol, read_word(record, offset)));
    }
}

static void patch_one(Protocol *protocol, uint8_t *record, uint32_t kind) {
    ProtocolOutbox *outbox = &protocol->outbox;
    patch_word(record, offsetof(RecordsHeader, sequence), outbox->sequence);
    outbox->sequence++;
    if (has_surface(kind)) {
        patch_word(record, records_header_bytes, protocol->message.surface);
    }
    if (has_component(kind)) {
        size_t offset = records_header_bytes + records_size_word;
        patch_word(record, offset, slot_final(protocol, read_word(record, offset)));
    }
    if (kind == records_kind_children) {
        patch_children(protocol, record);
    }
}

void patch_records(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    for (uint32_t place = protocol->message.start; place < outbox->used; place += outbox_record_length(outbox, place)) {
        patch_one(protocol, outbox_bytes(outbox) + place, outbox_record_kind(outbox, place));
    }
}

static void apply_children(Protocol *protocol, const uint8_t *record, uint32_t owner) {
    RecordsChildren children;
    memcpy(&children, record, sizeof children);
    if (children.template != RECORDS_NONE) {
        edges_add(protocol, owner, children.template);
    }
    for (uint32_t i = 0; i < children.count; i++) {
        edges_add(protocol, owner, read_word(record, children.list.offset + i * sizeof(uint32_t)));
    }
}

static uint32_t apply_component(Protocol *protocol, const uint8_t *record) {
    RecordsComponent component;
    memcpy(&component, record, sizeof component);
    ProtocolSlots *slots = &protocol->slots;
    slots->defined[component.component] = 1;
    slots->weighted[component.component] = false;
    slots->catalog[component.component] = component.catalog & UINT8_MAX;
    slots->type[component.component] = component.type & UINT16_MAX;
    edges_begin(protocol, component.component);
    return component.component;
}

void apply_components(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t owner = RECORDS_NONE;
    for (uint32_t place = protocol->message.start; place < outbox->used; place += outbox_record_length(outbox, place)) {
        uint32_t kind = outbox_record_kind(outbox, place);
        if (kind == records_kind_component) {
            owner = apply_component(protocol, outbox_view(outbox) + place);
        } else if (kind == records_kind_children && owner != RECORDS_NONE) {
            apply_children(protocol, outbox_view(outbox) + place, owner);
        } else if (kind == records_kind_property && owner != RECORDS_NONE) {
            uint32_t key = read_word(outbox_view(outbox) + place, offsetof(RecordsProperty, key));
            protocol->slots.weighted[owner] = protocol->slots.weighted[owner] || key == weight_slot;
        }
    }
}
