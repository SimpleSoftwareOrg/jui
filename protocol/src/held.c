#include <stddef.h>
#include <string.h>

#include "protocol/src/held.h"
#include "protocol/src/answer.h"

enum { word = sizeof(uint32_t), children_tag = 1, segment_head = 2, attribute_least = sizeof "assertive" - 1 };

static const char attribute_prefix[] = "@accessibility/";

typedef struct {
    uint32_t bytes;
    uint32_t next;
    bool attributes;
    bool listed;
} HeldComponent;

typedef struct {
    uint32_t index;
    uint32_t bytes;
    uint32_t next;
} HeldPart;

static bool is_attribute(const ProtocolText *key) {
    return key->length >= sizeof attribute_prefix && memcmp(key->bytes, attribute_prefix, sizeof attribute_prefix - 1) == 0;
}

static uint32_t value_bytes(const RecordsProperty *record, uint32_t least) {
    bool text = record->value == records_value_string;
    if (record->value == records_value_program) {
        return record->text.length - records_program_header_bytes;
    }
    if (!text && record->value != records_value_number) {
        return records_size_op;
    }
    return records_size_op + (text && record->text.length > least ? record->text.length : least);
}

static uint32_t attribute_bytes(const RecordsProperty *record, uint32_t key_length, HeldComponent *component) {
    uint32_t first = component->attributes ? 0 : word + records_program_header_bytes + records_size_op;
    component->attributes = true;
    return first + records_size_op + key_length - (sizeof attribute_prefix - 1) + value_bytes(record, attribute_least);
}

static uint32_t property_bytes(const Protocol *protocol, uint32_t place, HeldComponent *component) {
    ProtocolText key = record_key_text(protocol, place);
    RecordsProperty record;
    memcpy(&record, outbox_view(&protocol->outbox) + place, sizeof record);
    if (is_attribute(&key)) {
        return attribute_bytes(&record, key.length, component);
    }
    return word + records_program_header_bytes + value_bytes(&record, records_size_number);
}

static uint32_t children_bytes(const Protocol *protocol, uint32_t place, HeldComponent *component) {
    RecordsChildren record;
    memcpy(&record, outbox_view(&protocol->outbox) + place, sizeof record);
    uint32_t first = component->listed ? 0 : word + children_tag;
    component->listed = true;
    return first + (record.template != RECORDS_NONE ? word + record.path.length : (record.count + segment_head) * word);
}

static HeldComponent held_component(const Protocol *protocol, uint32_t place) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    HeldComponent component = {word, place + outbox_record_length(outbox, place), false, false};
    for (; component.next < outbox->used; component.next += outbox_record_length(outbox, component.next)) {
        uint32_t kind = outbox_record_kind(outbox, component.next);
        if (kind == records_kind_property) {
            component.bytes += property_bytes(protocol, component.next, &component);
        } else if (kind == records_kind_children) {
            component.bytes += children_bytes(protocol, component.next, &component);
        } else {
            break;
        }
    }
    return component;
}

static uint32_t word_at(const Protocol *protocol, uint32_t place, size_t offset) {
    uint32_t value = 0;
    memcpy(&value, outbox_view(&protocol->outbox) + place + offset, sizeof value);
    return value;
}

static HeldPart held_part(const Protocol *protocol, uint32_t place) {
    HeldPart part = {RECORDS_NONE, 0, place + outbox_record_length(&protocol->outbox, place)};
    uint32_t kind = outbox_record_kind(&protocol->outbox, place);
    if (kind == records_kind_component) {
        HeldComponent component = held_component(protocol, place);
        part.index = slot_final(protocol, word_at(protocol, place, offsetof(RecordsComponent, component)));
        part.bytes = room_text(component.bytes) - room_text(word);
        part.next = component.next;
    } else if (kind == records_kind_surface_metadata) {
        part.index = records_cap_component + protocol->message.surface;
        part.bytes = room_text(word_at(protocol, place, offsetof(RecordsSurfaceMetadata, metadata) + offsetof(RecordsSpan, length)));
    }
    return part;
}

static uint32_t too_large(Protocol *protocol, uint32_t peak) {
    static const uint8_t path[] = "/components";
    ProtocolText text = {path, sizeof path - 1};
    uint32_t held = protocol->held.bytes + (protocol->slots.live - protocol->slots.fresh) * room_text(word);
    protocol->held.needed = peak - held;
    protocol->held.free = held < protocol->held.renderer_bytes ? protocol->held.renderer_bytes - held : 0;
    return protocol_fail_at(protocol, records_code_validation_failed, limit_properties, &text);
}

uint32_t held_check(Protocol *protocol) {
    uint32_t held = protocol->held.bytes + slot_settled(protocol) * room_text(word);
    uint32_t peak = held;
    protocol->message.components = 0;
    for (uint32_t place = protocol->message.start; place < protocol->outbox.used;) {
        HeldPart part = held_part(protocol, place);
        if (part.index < records_cap_component && part.bytes > records_cap_component_bytes - word) {
            name_component(protocol, place);
            return protocol_fail_component(protocol, records_code_validation_failed, limit_component, "");
        }
        protocol->message.components += part.index < records_cap_component ? 1 : 0;
        held += part.index != RECORDS_NONE ? part.bytes - protocol->held.parts[part.index] : 0;
        peak = held > peak ? held : peak;
        place = part.next;
    }
    return peak <= protocol->held.renderer_bytes ? 0 : too_large(protocol, peak);
}

void held_keep(Protocol *protocol, uint32_t index, uint32_t bytes) {
    protocol->held.bytes += bytes - protocol->held.parts[index];
    protocol->held.parts[index] = bytes & UINT16_MAX;
}

void held_apply(Protocol *protocol) {
    for (uint32_t place = protocol->message.start; place < protocol->outbox.used;) {
        HeldPart part = held_part(protocol, place);
        if (part.index != RECORDS_NONE) {
            held_keep(protocol, part.index, part.bytes);
        }
        place = part.next;
    }
}
