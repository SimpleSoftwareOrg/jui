#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static uint32_t aligned(uint32_t value) {
    return (value + records_align - 1) / records_align * records_align;
}

void *outbox_start(ProtocolOutbox *outbox, uint32_t kind) {
    uint32_t size = records_layouts[kind].size;
    if (outbox->open || outbox->failed || size > outbox->limit - outbox->used) {
        outbox->failed = true;
        return NULL;
    }
    uint8_t *record = outbox_bytes(outbox) + outbox->used;
    RecordsHeader header = {size, kind, 0, 0};
    memset(record, 0, size);
    memcpy(record, &header, sizeof header);
    outbox->record = outbox->used;
    outbox->used += size;
    outbox->open = true;
    return record;
}

static uint32_t record_room(const ProtocolOutbox *outbox) {
    uint32_t inside = records_cap_record_bytes - (outbox->used - outbox->record);
    uint32_t left = outbox->limit - outbox->used;
    return inside < left ? inside : left;
}

uint32_t outbox_align(ProtocolOutbox *outbox) {
    uint32_t offset = aligned(outbox->used - outbox->record);
    uint32_t padding = offset - (outbox->used - outbox->record);
    if (!outbox->open || padding > record_room(outbox)) {
        outbox->failed = true;
        return 0;
    }
    memset(outbox_bytes(outbox) + outbox->used, 0, padding);
    outbox->used += padding;
    return offset;
}

bool outbox_append(ProtocolOutbox *outbox, const void *bytes, uint32_t length) {
    if (!outbox->open || outbox->failed || length > record_room(outbox)) {
        outbox->failed = true;
        return false;
    }
    if (length > 0) {
        memcpy(outbox_bytes(outbox) + outbox->used, bytes, length);
    }
    outbox->used += length;
    return true;
}

uint8_t *outbox_cursor(ProtocolOutbox *outbox, uint32_t *room) {
    *room = outbox->open && !outbox->failed ? record_room(outbox) : 0;
    return outbox_bytes(outbox) + outbox->used;
}

__attribute__((minsize)) RecordsSpan outbox_tail(ProtocolOutbox *outbox, const void *bytes, uint32_t length) {
    RecordsSpan empty = {0, 0};
    if (length == 0) {
        return empty;
    }
    uint32_t offset = outbox_align(outbox);
    if (!outbox_append(outbox, bytes, length)) {
        return empty;
    }
    return outbox_span(outbox, offset);
}

__attribute__((minsize)) bool outbox_finish(ProtocolOutbox *outbox) {
    (void)outbox_align(outbox);
    outbox->open = false;
    if (outbox->failed) {
        return false;
    }
    uint32_t length = outbox->used - outbox->record;
    memcpy(outbox_bytes(outbox) + outbox->record, &length, sizeof length);
    return true;
}

static void reverse(uint8_t *bytes, uint32_t start, uint32_t end) {
    uint32_t low = start;
    uint32_t high = end;
    while (low + records_align < high) {
        high -= records_align;
        uint8_t held[records_align];
        memcpy(held, bytes + low, records_align);
        memcpy(bytes + low, bytes + high, records_align);
        memcpy(bytes + high, held, records_align);
        low += records_align;
    }
}

void outbox_rotate(ProtocolOutbox *outbox, uint32_t start, uint32_t middle) {
    uint8_t *bytes = outbox_bytes(outbox);
    reverse(bytes, start, middle);
    reverse(bytes, middle, outbox->used);
    reverse(bytes, start, outbox->used);
}
