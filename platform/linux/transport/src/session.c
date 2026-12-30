#include <string.h>

#include "platform/linux/transport/src/internal.h"

static uint64_t backoff(const Transport *transport) {
    uint64_t delay = transport->retry_first;
    for (uint32_t i = 1; i < transport->status.failures && delay < transport->retry_cap; i++) {
        delay += delay;
    }
    return delay < transport->retry_cap ? delay : transport->retry_cap;
}

uint64_t transport_retry_delay(const Transport *transport) {
    if (transport->status.state != transport_state_waiting || transport->status.failures == 0) {
        return 0;
    }
    return backoff(transport);
}

static void release_delete(Transport *transport) {
    transport->pending_delete.state = transport_delete_state_none;
    transport->pending_delete.length = 0;
}

static bool delete_pending(const Transport *transport) {
    return transport->pending_delete.state == transport_delete_state_closing;
}

static void drop_json(Transport *transport) {
    uint32_t length = 0;
    const uint8_t *lines = protocol_json(&transport->protocol, &length);
    uint32_t before = transport->status.lines_dropped;
    for (uint32_t i = 0; i < length; i++) {
        transport->status.lines_dropped += lines[i] == '\n' ? 1 : 0;
    }
    bool acts = transport->stream_url.scheme != transport_scheme_http || transport->action_url.scheme != transport_scheme_none;
    if (acts && transport->status.lines_dropped > before) {
        transport->act_lost = true;
    }
    transport->protocol.json.left_out = false;
    protocol_json_drained(&transport->protocol, length);
}

static bool take_delete(Transport *transport, uint32_t waiting, uint32_t *size) {
    ProtocolOutbox *outbox = &transport->protocol.outbox;
    uint32_t added = outbox->committed - waiting;
    if (added > transport_delete_bytes) {
        return false;
    }
    *size = added;
    memcpy(transport->pending_delete.bytes, (const uint8_t *)outbox->words + waiting, added);
    outbox->committed = waiting;
    outbox->used = waiting;
    outbox->drained = 0;
    return true;
}

static bool stash_delete(Transport *transport, uint32_t *size) {
    Protocol *protocol = &transport->protocol;
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t waiting = outbox->committed - outbox->drained;
    uint32_t messages = outbox->messages;
    if (!protocol_close_surfaces(protocol)) {
        return false;
    }
    if (outbox->messages == messages) {
        *size = 0;
        return true;
    }
    return take_delete(transport, waiting, size);
}

static void mark_delete(Transport *transport) {
    if (transport->pending_delete.state == transport_delete_state_none) {
        transport->pending_delete.state = transport_delete_state_closing;
        transport->pending_delete.length = 0;
    }
    transport->reset_pending = true;
}

static void arm_delete(Transport *transport) {
    if (!delete_pending(transport)) {
        return;
    }
    uint32_t size = 0;
    if (!stash_delete(transport, &size)) {
        return;
    }
    transport->pending_delete.length = size;
    if (size > 0) {
        transport->pending_delete.state = transport_delete_state_held;
        return;
    }
    release_delete(transport);
    transport->reset_pending = false;
}

void session_failed(Transport *transport, uint32_t error, uint64_t now) {
    feed_release(transport, &transport->stream);
    bool lost_action = transport->action.phase == phase_connecting || transport->action.phase == phase_head;
    if (lost_action) {
        actions_failed(transport);
    } else {
        feed_release(transport, &transport->action);
        link_reset(&transport->action, link_action);
    }
    transport->status.http_status = transport->stream.status;
    link_reset(&transport->stream, link_stream);
    transport->status.error = error;
    transport->status.failures++;
    transport->status.state = transport_state_waiting;
    transport->status.retry_at = now + backoff(transport);
    drop_json(transport);
    transport->reset_pending = true;
    mark_delete(transport);
}

static void session_connect(Transport *transport, uint64_t now) {
    TransportLink *stream = &transport->stream;
    const TransportUrl *url = &transport->stream_url;
    link_reset(stream, link_stream);
    stream->started_at = now;
    transport->status.state = transport_state_connecting;
    uint32_t error = socket_open(stream, url);
    bool is_unix = url->scheme == transport_scheme_unix;
    bool websocket = url->scheme == transport_scheme_ws;
    bool requested = is_unix || (error == transport_error_none && (websocket ? http_upgrade(transport, stream, url) : http_get(stream, url)));
    if (error == transport_error_none && !requested) {
        error = transport_error_random;
    }
    if (error != transport_error_none) {
        session_failed(transport, error, now);
    }
}

void session_step(Transport *transport, uint64_t now) {
    TransportStatus *status = &transport->status;
    arm_delete(transport);
    if (status->state == transport_state_waiting && now >= status->retry_at) {
        session_connect(transport, now);
    }
    if (status->state == transport_state_connecting && now >= transport->stream.started_at + transport->open_timeout) {
        session_failed(transport, transport_error_timeout, now);
    }
}

void session_opened(Transport *transport) {
    transport->status.state = transport_state_open;
    transport->status.error = transport_error_none;
    transport->status.http_status = transport->stream.status;
    transport->status.sessions++;
}

void session_ended(Transport *transport) {
    feed_release(transport, &transport->stream);
    link_reset(&transport->stream, link_stream);
    transport->status.state = transport_state_ended;
}
