#ifndef JUI_WORKERS_RECORDS_H
#define JUI_WORKERS_RECORDS_H

#include <stdint.h>

enum {
    record_kind_surface = 1,
    record_kind_component = 2,
    record_kind_commit = 3,
    record_kind_input = 4,
    record_kind_action = 5,
    record_kind_limit = 6,
    record_component_cap = 1024,
    record_surface_cap = 4,
    record_type_cap = 16,
    record_input_pointer_down = 1,
    record_input_pointer_up = 2,
    record_input_key_down = 3,
    record_input_action_limit = 4,
    record_invalid = 0
};

typedef struct {
    uint32_t length;
    uint16_t kind;
    uint16_t reserved;
    uint32_t sequence;
    uint32_t cause;
} RecordHeader;

typedef struct {
    RecordHeader header;
    uint32_t surface;
    uint32_t columns;
} SurfaceRecord;

typedef struct {
    RecordHeader header;
    uint32_t surface;
    uint32_t component;
    uint32_t type;
    uint32_t child_count;
} ComponentRecord;

typedef struct {
    RecordHeader header;
    uint32_t surface;
    uint32_t component_total;
} CommitRecord;

typedef struct {
    RecordHeader header;
    uint32_t action;
    int32_t x;
    int32_t y;
    uint32_t code;
} InputRecord;

typedef struct {
    RecordHeader header;
    uint32_t surface;
    uint32_t component;
    uint32_t input_sequence;
    uint32_t reserved;
} ActionRecord;

uint32_t record_size_of(uint32_t kind);
uint32_t record_check(const uint8_t *bytes, uint32_t available);
uint32_t record_append(uint8_t *buffer, uint32_t used, uint32_t capacity, const void *record);
RecordHeader record_header(uint32_t kind, uint32_t sequence, uint32_t cause);

#endif
