#include <stddef.h>
#include <string.h>

#include "records/records.h"
#include "walk.h"

static void digest_bytes(WalkCounts *counts, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        counts->digest = (counts->digest ^ bytes[i]) * 1099511628211ull;
    }
}

static bool span_inside(const uint8_t *record, uint32_t length, uint32_t field, uint32_t size) {
    RecordsSpan span = {0, 0};
    memcpy(&span, record + field, sizeof span);
    if (span.length == 0) {
        return span.offset == 0;
    }
    return span.offset >= size && (uint64_t)span.offset + span.length <= length;
}

static bool program_inside(const uint8_t *program, uint32_t length, WalkCounts *counts) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    for (uint32_t i = 0; records_program_op(program, length, i, &instruction); i++) {
        uint8_t operand = records_op_shapes[instruction.code].operand;
        bool pooled = operand == (uint8_t)records_operand_text || operand == (uint8_t)records_operand_function ||
                      operand == (uint8_t)records_operand_number;
        if (pooled && (uint64_t)instruction.offset + instruction.length > length) {
            return false;
        }
        digest_bytes(counts, program + (pooled ? instruction.offset : 0), pooled ? instruction.length : 0);
    }
    counts->programs++;
    return true;
}

bool walk_program(const uint8_t *program, uint32_t length, bool constant_only, WalkCounts *counts) {
    if (!records_program_check(program, length, constant_only)) {
        return true;
    }
    return program_inside(program, length, counts);
}

static bool programs_inside(const RecordsHeader *header, WalkCounts *counts) {
    RecordsSpan span = {0, 0};
    bool constant_only = header->kind == records_kind_action;
    if (header->kind == records_kind_property) {
        const void *view = header;
        const RecordsProperty *property = view;
        span = property->value == (uint32_t)records_value_program ? property->text : span;
    }
    if (constant_only) {
        const void *view = header;
        const RecordsAction *action = view;
        span = action->payload;
    }
    return walk_program(records_span_bytes(header, span), span.length, constant_only, counts);
}

static bool children_inside(const RecordsHeader *header, WalkCounts *counts) {
    if (header->kind != records_kind_children) {
        return true;
    }
    const void *view = header;
    const RecordsChildren *children = view;
    uint32_t component = 0;
    for (uint32_t i = 0; records_child(children, i, &component); i++) {
        if (component >= (uint32_t)records_cap_component || (uint64_t)(i + 1) * 4 > children->list.length) {
            return false;
        }
        counts->children++;
    }
    return true;
}

static bool fields_inside(const uint8_t *record, uint32_t length, WalkCounts *counts) {
    const void *view = record;
    const RecordsHeader *header = view;
    const RecordsLayout *layout = &records_layouts[header->kind];
    for (uint32_t i = 0; i < layout->span_count; i++) {
        RecordsSpan span = {0, 0};
        if (!span_inside(record, length, layout->spans[i], layout->size)) {
            return false;
        }
        memcpy(&span, record + layout->spans[i], sizeof span);
        digest_bytes(counts, records_span_bytes(header, span), span.length);
    }
    return programs_inside(header, counts) && children_inside(header, counts);
}

bool walk_records(const uint8_t *bytes, uint32_t size, WalkCounts *counts) {
    uint32_t offset = 0;
    while (offset < size) {
        uint32_t length = records_check(bytes + offset, size - offset);
        if (length == 0) {
            return true;
        }
        RecordsHeader header;
        memcpy(&header, bytes + offset, sizeof header);
        if (length > size - offset || length % 8 != 0 || length < records_layouts[header.kind].size) {
            return false;
        }
        if (!fields_inside(bytes + offset, length, counts)) {
            return false;
        }
        counts->records++;
        offset += length;
    }
    return true;
}
