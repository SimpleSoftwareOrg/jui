#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static void batch_start(Protocol *protocol) {
    ProtocolBatch *batch = &protocol->batch;
    batch->mode = batch_open;
    batch->depth = protocol->tokenizer.depth;
    batch->idle = true;
    protocol->start_pending = true;
    protocol->message.active = false;
}

bool batch_begin(Protocol *protocol, const JsonEvent *event) {
    if (protocol->batch.mode != batch_none || event->kind != json_event_array_begin) {
        return false;
    }
    batch_start(protocol);
    return true;
}

bool batch_wrapper(const Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    const ProtocolMessage *message = &protocol->message;
    bool first = message->kind == message_none && !message->has_version && message->depth == 1;
    if (!first || protocol->batch.mode != batch_none || !text_is(key, "messages")) {
        return false;
    }
    frame->current = slot_messages;
    return true;
}

uint32_t batch_list(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_array_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "messages must be an array of messages");
    }
    frame_pop(protocol);
    batch_start(protocol);
    return 0;
}

static void batch_close(Protocol *protocol) {
    protocol->batch.mode = batch_closed;
    protocol->message.active = false;
}

bool batch_event(Protocol *protocol, const JsonEvent *event) {
    ProtocolBatch *batch = &protocol->batch;
    if (batch->mode == batch_closed) {
        return true;
    }
    if (batch->mode == batch_none || !batch->idle) {
        return false;
    }
    if (event->kind == json_event_array_end) {
        batch_close(protocol);
        return true;
    }
    batch->idle = false;
    if (event->kind != json_event_object_begin) {
        protocol_fail(protocol, records_code_validation_failed, "A message must be a JSON object");
        return true;
    }
    frame_push(protocol, context_envelope, false);
    return true;
}

void batch_after(Protocol *protocol, const JsonEvent *event) {
    ProtocolBatch *batch = &protocol->batch;
    bool opening = event->kind == json_event_object_begin || event->kind == json_event_array_begin;
    if (batch->mode != batch_open || batch->idle || protocol->tokenizer.depth != batch->depth || opening) {
        return;
    }
    finish_message(protocol);
    batch->idle = true;
    protocol->start_pending = true;
}

uint32_t batch_base(const Protocol *protocol) {
    return protocol->batch.mode == batch_open ? protocol->batch.depth : 0;
}
