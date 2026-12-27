#include <stddef.h>
#include <string.h>

#include "records/records.h"

_Static_assert(sizeof(RecordsHeader) == records_header_bytes, "RecordsHeader");
_Static_assert(sizeof(RecordsSpan) == records_size_span, "RecordsSpan");
_Static_assert(sizeof(uint32_t) == records_size_word, "uint32_t");

bool records_from_protocol(uint32_t kind) {
    return kind < records_kind_pointer || kind == records_kind_log_append || kind == records_kind_answered;
}

static uint32_t aligned_up(uint32_t value) {
    return (value + records_align - 1) / records_align * records_align;
}

static uint32_t word_at(const uint8_t *bytes, uint32_t offset) {
    uint32_t value = 0;
    memcpy(&value, bytes + offset, sizeof value);
    return value;
}

static bool header_fits(const RecordsHeader *header, uint32_t available) {
    if (header->kind == 0 || header->kind >= records_kind_count) {
        return false;
    }
    uint32_t size = records_layouts[header->kind].size;
    bool inside = header->length <= available && header->length <= records_cap_record_bytes;
    return inside && header->length >= size && header->length % records_align == 0;
}

static bool span_fits(RecordsSpan span, uint32_t size, uint32_t length) {
    if (span.length == 0) {
        return span.offset == 0;
    }
    return span.offset >= size && span.offset <= length && span.length <= length - span.offset;
}

static bool spans_fit(const uint8_t *bytes, const RecordsLayout *layout, uint32_t length) {
    for (uint32_t i = 0; i < layout->span_count; i++) {
        RecordsSpan span = {0, 0};
        memcpy(&span, bytes + layout->spans[i], sizeof span);
        if (!span_fits(span, layout->size, length)) {
            return false;
        }
    }
    return true;
}

static bool indexes_fit(const uint8_t *bytes, const RecordsLayout *layout) {
    for (uint32_t i = 0; i < layout->index_count; i++) {
        uint32_t value = word_at(bytes, layout->indexes[i]);
        bool optional = ((layout->optional >> i) & 1) != 0;
        if (value >= layout->caps[i] && !(optional && value == RECORDS_NONE)) {
            return false;
        }
    }
    return true;
}

uint32_t records_check(const uint8_t *bytes, uint32_t available) {
    RecordsHeader header = {0, 0, 0, 0};
    if (bytes == NULL || available < records_header_bytes) {
        return 0;
    }
    memcpy(&header, bytes, sizeof header);
    if (!header_fits(&header, available)) {
        return 0;
    }
    const RecordsLayout *layout = &records_layouts[header.kind];
    if (layout->span_count == 0 && header.length != layout->size) {
        return 0;
    }
    if (!spans_fit(bytes, layout, header.length) || !indexes_fit(bytes, layout)) {
        return 0;
    }
    return header.length;
}

bool records_hello_matches(const RecordsHello *hello) {
    return hello->layout_hash == records_layout_hash && hello->version == records_format;
}

const uint8_t *records_span_bytes(const RecordsHeader *header, RecordsSpan span) {
    const uint8_t *start = (const uint8_t *)header;
    return start + span.offset;
}

bool records_child(const RecordsChildren *children, uint32_t position, uint32_t *component) {
    if (position >= children->count || children->count > children->list.length / records_size_word) {
        return false;
    }
    uint32_t value = word_at(records_span_bytes(&children->header, children->list), position * records_size_word);
    if (value >= records_cap_component) {
        return false;
    }
    *component = value;
    return true;
}

void records_writer_open(RecordsWriter *writer, uint8_t *buffer, uint32_t capacity, uint32_t first_sequence) {
    writer->buffer = buffer;
    writer->capacity = capacity - capacity % records_align;
    writer->used = 0;
    writer->start = 0;
    writer->sequence = first_sequence;
    writer->open = false;
    writer->failed = false;
}

void *records_writer_start(RecordsWriter *writer, uint32_t kind, uint32_t cause) {
    bool known = kind > 0 && kind < records_kind_count;
    if (writer->open || !known || writer->capacity - writer->used < records_layouts[kind].size) {
        writer->failed = true;
        return NULL;
    }
    uint8_t *record = writer->buffer + writer->used;
    RecordsHeader header = {records_layouts[kind].size, kind, writer->sequence, cause};
    memset(record, 0, header.length);
    memcpy(record, &header, sizeof header);
    writer->start = writer->used;
    writer->used += header.length;
    writer->sequence++;
    writer->open = true;
    return record;
}

RecordsSpan records_writer_tail(RecordsWriter *writer, const void *bytes, uint32_t length) {
    RecordsSpan span = {0, 0};
    if (!writer->open || length == 0) {
        return span;
    }
    uint32_t offset = aligned_up(writer->used - writer->start);
    uint32_t room = writer->capacity - writer->start;
    if (length > records_cap_record_bytes - offset || offset + length > room) {
        writer->failed = true;
        return span;
    }
    memset(writer->buffer + writer->used, 0, writer->start + offset - writer->used);
    memcpy(writer->buffer + writer->start + offset, bytes, length);
    writer->used = writer->start + offset + length;
    span.offset = offset;
    span.length = length;
    return span;
}

uint32_t records_writer_finish(RecordsWriter *writer) {
    if (!writer->open) {
        return 0;
    }
    writer->open = false;
    uint32_t length = aligned_up(writer->used - writer->start);
    if (writer->failed || length > writer->capacity - writer->start) {
        writer->used = writer->start;
        writer->failed = true;
        return 0;
    }
    memset(writer->buffer + writer->used, 0, writer->start + length - writer->used);
    memcpy(writer->buffer + writer->start, &length, sizeof length);
    writer->used = writer->start + length;
    return length;
}
