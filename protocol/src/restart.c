#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

bool protocol_idle(const Protocol *protocol) {
    return json_idle(&protocol->tokenizer) && !protocol->start_pending;
}

void protocol_discard(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    if (message->active && !message->failed) {
        message_rollback(protocol);
    }
    message->active = false;
    message->depth = 0;
    protocol->start_pending = false;
    protocol->batch.mode = batch_none;
    json_open(&protocol->tokenizer);
}

static uint32_t active_surfaces(const Protocol *protocol) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < records_cap_surface; slot++) {
        count += protocol->surfaces.active[slot] ? 1 : 0;
    }
    return count;
}

static bool write_delete(ProtocolOutbox *outbox, uint32_t slot, uint32_t sequence) {
    RecordsSurfaceDelete *record = outbox_start(outbox, records_kind_surface_delete);
    if (record == NULL) {
        return false;
    }
    record->header.sequence = sequence;
    record->surface = slot;
    return outbox_finish(outbox);
}

static bool write_close_commit(ProtocolOutbox *outbox, uint32_t sequence) {
    RecordsCommit *record = outbox_start(outbox, records_kind_commit);
    if (record == NULL) {
        return false;
    }
    record->header.sequence = sequence;
    record->message = outbox->messages;
    return outbox_finish(outbox);
}

static bool write_deletes(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t sequence = outbox->sequence;
    for (uint32_t slot = 0; slot < records_cap_surface; slot++) {
        if (protocol->surfaces.active[slot] && !write_delete(outbox, slot, sequence)) {
            return false;
        }
        sequence += protocol->surfaces.active[slot] ? 1 : 0;
    }
    if (!write_close_commit(outbox, sequence)) {
        return false;
    }
    outbox->sequence = sequence + 1;
    return true;
}

static void destroy_surfaces(Protocol *protocol) {
    for (uint32_t slot = 0; slot < records_cap_surface; slot++) {
        if (protocol->surfaces.active[slot]) {
            surface_destroy(protocol, slot);
        }
    }
    slot_commit(protocol);
}

bool protocol_close_surfaces(Protocol *protocol) {
    protocol_discard(protocol);
    if (active_surfaces(protocol) == 0) {
        return true;
    }
    if (!outbox_room_for_message(&protocol->outbox)) {
        return false;
    }
    outbox_begin_message(&protocol->outbox);
    if (!write_deletes(protocol)) {
        outbox_rewind(&protocol->outbox, protocol->outbox.committed);
        return false;
    }
    destroy_surfaces(protocol);
    protocol->outbox.messages++;
    outbox_commit(&protocol->outbox);
    return true;
}
