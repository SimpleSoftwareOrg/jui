#include "internal.h"

#include <string.h>

static const uint8_t zeros[records_align] = {0};

uint32_t sink_padded(uint32_t length) {
    return (length + records_align - 1) / records_align * records_align;
}

bool sink_open(Sink *sink, RecordsHeader *header, uint32_t kind, uint32_t length) {
    header->length = length;
    header->kind = kind;
    header->sequence = 0;
    header->cause = 0;
    if (!jui_replay_open(sink->replay, jui_replay_snapshot, length)) {
        sink->whole = false;
        return false;
    }
    sink->records++;
    return true;
}

void sink_close(Sink *sink, uint32_t written, uint32_t length) {
    if (written < length) {
        jui_replay_put(sink->replay, zeros, length - written);
    }
}

void sink_fixed(Sink *sink, RecordsHeader *header, uint32_t kind, uint32_t size) {
    if (sink_open(sink, header, kind, size)) {
        jui_replay_put(sink->replay, header, size);
    }
}
