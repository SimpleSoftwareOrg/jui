#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { outbox_bytes_total = protocol_record_outbox_bytes };

uint8_t *outbox_bytes(ProtocolOutbox *outbox) {
    return (uint8_t *)outbox->words;
}

const uint8_t *outbox_view(const ProtocolOutbox *outbox) {
    return (const uint8_t *)outbox->words;
}

static uint32_t aligned(uint32_t value) {
    return (value + records_align - 1) / records_align * records_align;
}

void outbox_open(ProtocolOutbox *outbox) {
    outbox->drained = 0;
    outbox->committed = 0;
    outbox->used = 0;
    outbox->limit = outbox_bytes_total;
    outbox->sequence = 1;
    outbox->messages = 0;
    outbox->open = false;
    outbox->failed = false;
}

bool outbox_room_for_message(ProtocolOutbox *outbox) {
    uint32_t waiting = outbox->committed - outbox->drained;
    if (outbox->drained > 0) {
        memmove(outbox_bytes(outbox), outbox_bytes(outbox) + outbox->drained, waiting);
        outbox->drained = 0;
        outbox->committed = waiting;
        outbox->used = waiting;
    }
    return waiting <= protocol_record_reserve_bytes;
}

void outbox_begin_message(ProtocolOutbox *outbox) {
    outbox->used = outbox->committed;
    outbox->limit = outbox->committed + outbox_bytes_total - protocol_record_reserve_bytes;
    outbox->open = false;
    outbox->failed = false;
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

void outbox_advance(ProtocolOutbox *outbox, uint32_t length) {
    outbox->used += length;
}

RecordsSpan outbox_span(const ProtocolOutbox *outbox, uint32_t offset) {
    RecordsSpan span = {offset, outbox->used - outbox->record - offset};
    if (span.length == 0) {
        span.offset = 0;
    }
    return span;
}

RecordsSpan outbox_tail(ProtocolOutbox *outbox, const void *bytes, uint32_t length) {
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

void *outbox_record(ProtocolOutbox *outbox) {
    return outbox_bytes(outbox) + outbox->record;
}

bool outbox_finish(ProtocolOutbox *outbox) {
    outbox_align(outbox);
    outbox->open = false;
    if (outbox->failed) {
        return false;
    }
    uint32_t length = outbox->used - outbox->record;
    memcpy(outbox_bytes(outbox) + outbox->record, &length, sizeof length);
    return true;
}

void outbox_abandon(ProtocolOutbox *outbox) {
    outbox->used = outbox->record;
    outbox->open = false;
}

void outbox_rewind(ProtocolOutbox *outbox, uint32_t position) {
    outbox->used = position;
    outbox->open = false;
    outbox->failed = false;
}

static void reverse(uint8_t *bytes, uint32_t start, uint32_t end) {
    uint32_t low = start;
    uint32_t high = end;
    while (low + 1 < high) {
        high--;
        uint8_t held = bytes[low];
        bytes[low] = bytes[high];
        bytes[high] = held;
        low++;
    }
}

void outbox_rotate(ProtocolOutbox *outbox, uint32_t start, uint32_t middle) {
    uint8_t *bytes = outbox_bytes(outbox);
    reverse(bytes, start, middle);
    reverse(bytes, middle, outbox->used);
    reverse(bytes, start, outbox->used);
}

void outbox_commit(ProtocolOutbox *outbox) {
    outbox->committed = outbox->used;
}

void outbox_drain(ProtocolOutbox *outbox, uint32_t length) {
    uint32_t waiting = outbox->committed - outbox->drained;
    outbox->drained += length < waiting ? length : waiting;
}

uint32_t outbox_record_length(const ProtocolOutbox *outbox, uint32_t position) {
    uint32_t length = 0;
    memcpy(&length, outbox_view(outbox) + position, sizeof length);
    return length;
}

uint32_t outbox_record_kind(const ProtocolOutbox *outbox, uint32_t position) {
    RecordsHeader header = {0, 0, 0, 0};
    memcpy(&header, outbox_view(outbox) + position, sizeof header);
    return header.kind;
}
