#include "internal.h"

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

void sink_fixed(Sink *sink, const RecordsHeader *record, uint32_t size) {
    RecordsHeader header;
    if (record->kind != 0 && sink_open(sink, &header, record->kind, size)) {
        jui_replay_put(sink->replay, &header, sizeof header);
        jui_replay_put(sink->replay, record + 1, size - sizeof header);
    }
}

void snapshot_slot(const JuiEngine *engine, uint32_t *row) {
    *row = jui_component_slot_id(&engine->tables, *row);
}
