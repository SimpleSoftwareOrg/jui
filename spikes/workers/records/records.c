#include "records.h"

enum {
    surface_column_cap = 64
};

uint32_t record_size_of(uint32_t kind) {
    switch (kind) {
    case record_kind_surface:
        return sizeof(SurfaceRecord);
    case record_kind_component:
        return sizeof(ComponentRecord);
    case record_kind_commit:
        return sizeof(CommitRecord);
    case record_kind_input:
        return sizeof(InputRecord);
    case record_kind_action:
        return sizeof(ActionRecord);
    default:
        return record_invalid;
    }
}

static uint32_t surface_fields_valid(const SurfaceRecord *record) {
    return record->surface < record_surface_cap && record->columns > 0 && record->columns <= surface_column_cap;
}

static uint32_t component_fields_valid(const ComponentRecord *record) {
    return record->surface < record_surface_cap && record->component < record_component_cap &&
           record->type < record_type_cap;
}

static uint32_t commit_fields_valid(const CommitRecord *record) {
    return record->surface < record_surface_cap && record->component_total <= record_component_cap;
}

static uint32_t input_fields_valid(const InputRecord *record) {
    return record->action > 0 && record->action < record_input_action_limit;
}

static uint32_t action_fields_valid(const ActionRecord *record) {
    return record->surface < record_surface_cap && record->component < record_component_cap;
}

static uint32_t fields_valid(const RecordHeader *header) {
    switch (header->kind) {
    case record_kind_surface:
        return surface_fields_valid((const SurfaceRecord *)header);
    case record_kind_component:
        return component_fields_valid((const ComponentRecord *)header);
    case record_kind_commit:
        return commit_fields_valid((const CommitRecord *)header);
    case record_kind_input:
        return input_fields_valid((const InputRecord *)header);
    default:
        return action_fields_valid((const ActionRecord *)header);
    }
}

uint32_t record_check(const uint8_t *bytes, uint32_t available) {
    if (available < sizeof(RecordHeader) || ((uintptr_t)bytes & (sizeof(uint32_t) - 1)) != 0) {
        return record_invalid;
    }
    const RecordHeader *header = (const RecordHeader *)bytes;
    uint32_t expected = record_size_of(header->kind);
    if (expected == record_invalid || header->length != expected || expected > available) {
        return record_invalid;
    }
    return fields_valid(header) ? expected : record_invalid;
}

uint32_t record_append(uint8_t *buffer, uint32_t used, uint32_t capacity, const void *record) {
    uint32_t length = ((const RecordHeader *)record)->length;
    if (length > capacity - used) {
        return used;
    }
    __builtin_memcpy(buffer + used, record, length);
    return used + length;
}

RecordHeader record_header(uint32_t kind, uint32_t sequence, uint32_t cause) {
    RecordHeader header = {record_size_of(kind), (uint16_t)kind, 0, sequence, cause};
    return header;
}
