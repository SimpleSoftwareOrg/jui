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
    for (uint32_t slot = surface_from(protocol, 0); slot != RECORDS_NONE; slot = surface_from(protocol, slot + 1)) {
        if (!write_delete(outbox, slot, sequence)) {
            return false;
        }
        sequence++;
    }
    if (!write_close_commit(outbox, sequence)) {
        return false;
    }
    outbox->sequence = sequence + 1;
    return true;
}

static void destroy_surfaces(Protocol *protocol) {
    for (uint32_t slot = surface_from(protocol, 0); slot != RECORDS_NONE; slot = surface_from(protocol, slot + 1)) {
        surface_destroy(protocol, slot);
    }
    slot_commit(protocol);
}

static bool started(ProtocolOutbox *outbox) {
    if (!outbox_room_for_message(outbox)) {
        return false;
    }
    outbox_begin_message(outbox);
    return true;
}

static bool finished(ProtocolOutbox *outbox, bool written) {
    if (!written) {
        outbox_rewind(outbox, outbox->committed);
        return false;
    }
    outbox->messages++;
    outbox_commit(outbox);
    return true;
}

static bool write_lost(ProtocolOutbox *outbox, uint32_t action) {
    uint32_t commit = outbox->sequence + 1;
    RecordsError *record = outbox_start(outbox, records_kind_error);
    if (record == NULL) {
        return false;
    }
    record->header.sequence = outbox->sequence;
    record->header.cause = action;
    record->code = records_code_act_lost;
    record->surface = RECORDS_NONE;
    record->component = RECORDS_NONE;
    if (!outbox_finish(outbox) || !write_close_commit(outbox, commit)) {
        return false;
    }
    outbox->sequence = commit + 1;
    return true;
}

bool press_unsent(Protocol *protocol, uint32_t action) {
    ProtocolOutbox *outbox = &protocol->outbox;
    return protocol_idle(protocol) && started(outbox) && finished(outbox, write_lost(outbox, action));
}

bool protocol_act_lost(Protocol *protocol) {
    return press_unsent(protocol, 0);
}

__attribute__((minsize)) bool protocol_close_surfaces(Protocol *protocol) {
    protocol->surfaces.lost.present = false;
    protocol_discard(protocol);
    if (surface_from(protocol, 0) == RECORDS_NONE) {
        return true;
    }
    if (!started(&protocol->outbox) || !finished(&protocol->outbox, write_deletes(protocol))) {
        return false;
    }
    destroy_surfaces(protocol);
    return true;
}
