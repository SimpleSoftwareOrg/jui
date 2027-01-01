#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"

static const uint8_t no_bytes[1] = {0};

static void write_hello(Protocol *protocol) {
    ProtocolOutbox *outbox = &protocol->outbox;
    outbox_begin_message(outbox);
    RecordsHello *hello = outbox_start(outbox, records_kind_hello);
    if (hello == NULL) {
        return;
    }
    hello->header.sequence = outbox->sequence;
    hello->layout_hash = records_layout_hash;
    hello->version = records_format;
    hello->role = records_role_protocol;
    if (outbox_finish(outbox)) {
        outbox->sequence++;
        outbox_commit(outbox);
    }
}

ProtocolConfig protocol_config_default(void) {
    ProtocolConfig config = {false, protocol_catalog_defaults, protocol_catalog_default_count};
    return config;
}

static void session_open(Protocol *protocol) {
    memset(&protocol->calls, 0, sizeof protocol->calls);
    memset(&protocol->batch, 0, sizeof protocol->batch);
    protocol->action_metadata.held = false;
}

static void json_reset(ProtocolJsonOut *json) {
    json->drained = 0;
    json->used = 0;
    json->answering = false;
    json->left_out = false;
}

__attribute__((minsize)) void protocol_open(Protocol *protocol, const ProtocolConfig *config) {
    protocol->strict = config->strict;
    protocol->allowed = config->strict ? 0 : protocol_allow_all;
    protocol->start_pending = false;
    protocol->refused = 0;
    protocol->errors = 0;
    json_open(&protocol->tokenizer);
    memset(&protocol->message, 0, sizeof protocol->message);
    catalogs_open(protocol, config);
    surfaces_open(protocol);
    session_open(protocol);
    slots_open(&protocol->slots);
    edges_open(protocol);
    nodes_open(protocol);
    records_program_reset(&protocol->program);
    outbox_open(&protocol->outbox);
    json_reset(&protocol->json);
    memset(&protocol->press, 0, sizeof protocol->press);
    write_hello(protocol);
}

static bool start_message(Protocol *protocol) {
    if ((!protocol->json.answering && !json_room(protocol, protocol_error_line_bytes)) || !outbox_room_for_message(&protocol->outbox)) {
        return false;
    }
    ProtocolMessage *message = &protocol->message;
    uint32_t transaction = message->transaction + 1;
    memset(message, 0, offsetof(ProtocolMessage, surface_id));
    message->transaction = transaction;
    message->component.listing = false;
    message->surface = RECORDS_NONE;
    message->catalog_slot = RECORDS_NONE;
    message->version = RECORDS_NONE;
    message->surface_id.present = false;
    message->surface_id.length = 0;
    message->active = true;
    outbox_begin_message(&protocol->outbox);
    message->start = protocol->outbox.used;
    protocol->start_pending = false;
    return true;
}

static uint32_t begin_document(Protocol *protocol, const JsonEvent *event) {
    if (batch_begin(protocol, event)) {
        return 0;
    }
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "A message must be a JSON object");
    }
    (void)frame_push(protocol, context_envelope, false);
    return 0;
}

static uint32_t value_inner(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    switch (frame->context) {
    case context_component_list:
        return component_begin(protocol, event);
    case context_component:
        return component_value(protocol, frame, event);
    case context_value:
        return program_value(protocol, frame, event);
    case context_data:
        return data_value(protocol, frame, event);
    case context_window:
        return window_value(protocol, frame, event);
    case context_accessibility:
        return accessibility_value(protocol, frame, event);
    case context_log:
        return log_message_line(protocol, event);
    default:
        return skip_value(protocol, event->kind);
    }
}

static uint32_t accept_value(Protocol *protocol, const JsonEvent *event) {
    if (protocol->message.depth == 0) {
        return begin_document(protocol, event);
    }
    ProtocolFrame *frame = frame_top(protocol);
    frame->elements += frame->is_array ? 1 : 0;
    if (frame->current == slot_skip && frame->context != context_value) {
        return skip_value(protocol, event->kind);
    }
    switch (frame->context) {
    case context_envelope:
        return envelope_value(protocol, frame, event);
    case context_payload:
        return payload_value(protocol, frame, event);
    default:
        return value_inner(protocol, frame, event);
    }
}

static uint32_t key_inner(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    switch (frame->context) {
    case context_data:
        return data_key(protocol, frame, key);
    case context_window:
        return window_key(protocol, frame, key);
    case context_accessibility:
        return accessibility_key(protocol, frame, key);
    default:
        frame->current = slot_skip;
        return 0;
    }
}

static uint32_t accept_key(Protocol *protocol, const JsonEvent *event) {
    ProtocolFrame *frame = frame_top(protocol);
    ProtocolText key = {event->text, event->length};
    path_set_key(protocol, frame, &key);
    switch (frame->context) {
    case context_envelope:
        return envelope_key(protocol, frame, &key);
    case context_payload:
        return payload_key(protocol, frame, &key);
    case context_component:
        return component_key(protocol, frame, &key);
    case context_value:
        return program_key(protocol, frame, &key);
    default:
        return key_inner(protocol, frame, &key);
    }
}

static uint32_t close_frame(Protocol *protocol) {
    ProtocolFrame *frame = frame_top(protocol);
    if (frame->context == context_value) {
        return program_close(protocol, frame);
    }
    if (frame->context == context_component) {
        return component_end(protocol);
    }
    if (frame->context == context_log) {
        return log_message_close(protocol);
    }
    frame_pop(protocol);
    return 0;
}

static void fail_tokenizer(Protocol *protocol, uint32_t error) {
    const char *text = error == json_error_string ? limit_string : "Malformed JSON";
    text = error == json_error_number ? limit_number : text;
    bool deep = error == json_error_depth;
    (void)protocol_fail(protocol, deep ? records_code_recursion_limit_exceeded : records_code_validation_failed, deep ? limit_depth : text);
}

void finish_message(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    if (message->active && !message->failed) {
        (void)commit_message(protocol);
    }
    if (message->active && message->deferred) {
        call_answer(protocol);
    }
    message->active = false;
}

static void finish_document(Protocol *protocol, const JsonEvent *event) {
    ProtocolMessage *message = &protocol->message;
    if (message->active && !message->failed && event->kind != json_event_end) {
        fail_tokenizer(protocol, event->error);
    } else if (protocol->batch.mode != batch_none) {
        message->active = message->active && message->deferred;
    }
    finish_message(protocol);
    protocol->batch.mode = batch_none;
}

static void message_event(Protocol *protocol, const JsonEvent *event) {
    uint32_t kind = event->kind;
    if (kind == json_event_key) {
        accept_key(protocol, event);
    } else if (kind == json_event_object_end || kind == json_event_array_end) {
        close_frame(protocol);
    } else if (protocol->message.depth > protocol_depth_cap) {
        (void)protocol_fail(protocol, records_code_recursion_limit_exceeded, limit_depth);
    } else {
        accept_value(protocol, event);
    }
}

static void route_event(Protocol *protocol, const JsonEvent *event) {
    ProtocolMessage *message = &protocol->message;
    if (message->active && !message->failed) {
        message_event(protocol, event);
    } else if (message->active && message->deferred) {
        call_scan(protocol, event);
    }
}

static void handle_event(Protocol *protocol, const JsonEvent *event) {
    if (event->kind == json_event_start) {
        protocol->start_pending = true;
    } else if (event->kind == json_event_end || event->kind == json_event_error) {
        finish_document(protocol, event);
    } else if (event->kind != json_event_none) {
        if (!batch_event(protocol, event)) {
            route_event(protocol, event);
        }
        batch_after(protocol, event);
    }
}

__attribute__((minsize)) static void run(Protocol *protocol, const uint8_t *bytes, uint32_t length, uint32_t *consumed) {
    bool more = true;
    while (more) {
        if (protocol->start_pending && !start_message(protocol)) {
            return;
        }
        JsonEvent event;
        *consumed += json_next(&protocol->tokenizer, bytes + *consumed, length - *consumed, &event);
        more = event.kind != json_event_none;
        handle_event(protocol, &event);
    }
}

uint32_t protocol_feed(Protocol *protocol, const uint8_t *bytes, uint32_t length) {
    uint32_t consumed = 0;
    run(protocol, bytes == NULL ? no_bytes : bytes, bytes == NULL ? 0 : length, &consumed);
    press_tell(protocol);
    return consumed;
}

void protocol_finish(Protocol *protocol) {
    uint32_t consumed = 0;
    json_end_of_input(&protocol->tokenizer);
    run(protocol, no_bytes, 0, &consumed);
}

const uint8_t *protocol_records(const Protocol *protocol, uint32_t *length) {
    *length = protocol->outbox.committed - protocol->outbox.drained;
    return outbox_view(&protocol->outbox) + protocol->outbox.drained;
}

void protocol_records_drained(Protocol *protocol, uint32_t length) {
    outbox_drain(&protocol->outbox, length);
}

const uint8_t *protocol_json(const Protocol *protocol, uint32_t *length) {
    *length = protocol->json.used - protocol->json.drained;
    return protocol->json.bytes + protocol->json.drained;
}

void protocol_json_drained(Protocol *protocol, uint32_t length) {
    uint32_t waiting = protocol->json.used - protocol->json.drained;
    protocol->json.drained += length < waiting ? length : waiting;
    json_tell_left_out(protocol);
}
