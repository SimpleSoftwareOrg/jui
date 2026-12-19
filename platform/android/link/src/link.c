#include "platform/android/link/link.h"

#include <string.h>

static const char event_key[] = "event";

enum { event_length = sizeof event_key - 1, dropped_ops = 2, smallest_wrap = 3 };

static RecordsOp op_at(const uint8_t *program, uint32_t position) {
    RecordsOp instruction;
    memcpy(&instruction, program + records_program_header_bytes + position * records_size_op, sizeof instruction);
    return instruction;
}

static bool wrapped(const uint8_t *program, uint32_t length, const RecordsProgram *head) {
    if (!records_program_check(program, length, true) || head->op_count < smallest_wrap) {
        return false;
    }
    RecordsOp key = op_at(program, 0);
    RecordsOp root = op_at(program, head->op_count - 1);
    bool named = key.code == records_op_string && key.length == event_length && memcmp(program + key.offset, event_key, event_length) == 0;
    return named && root.code == records_op_object && root.count == 1;
}

static void shift_ops(uint8_t *program, uint32_t count) {
    uint32_t shift = dropped_ops * records_size_op;
    for (uint32_t i = 0; i < count; i++) {
        RecordsOp instruction = op_at(program, i + 1);
        instruction.offset -= instruction.length > 0 ? shift : 0;
        memcpy(program + records_program_header_bytes + i * records_size_op, &instruction, sizeof instruction);
    }
}

static uint32_t unwrap_program(uint8_t *program, uint32_t length) {
    RecordsProgram head = {0, 0};
    if (length < sizeof head) {
        return 0;
    }
    memcpy(&head, program, sizeof head);
    if (!wrapped(program, length, &head)) {
        return 0;
    }
    uint32_t count = head.op_count - dropped_ops;
    uint32_t pool_start = records_program_header_bytes + head.op_count * records_size_op;
    shift_ops(program, count);
    memmove(program + records_program_header_bytes + count * records_size_op, program + pool_start, head.pool_bytes);
    head.op_count = count;
    memcpy(program, &head, sizeof head);
    return length - dropped_ops * records_size_op;
}

bool link_unwrap_event(uint8_t *record, uint32_t length) {
    RecordsAction action;
    if (length < sizeof action || records_check(record, length) != length) {
        return false;
    }
    memcpy(&action, record, sizeof action);
    bool inside = action.payload.offset <= length && action.payload.length <= length - action.payload.offset;
    if (action.header.kind != records_kind_action || !inside) {
        return false;
    }
    uint32_t shorter = unwrap_program(record + action.payload.offset, action.payload.length);
    if (shorter == 0) {
        return false;
    }
    action.payload.length = shorter;
    memcpy(record, &action, sizeof action);
    return true;
}

uint32_t link_unwrap_all(uint8_t *records, uint32_t length) {
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < length;) {
        uint32_t size = records_check(records + offset, length - offset);
        if (size == 0) {
            return count;
        }
        count += link_unwrap_event(records + offset, size) ? 1 : 0;
        offset += size;
    }
    return count;
}
