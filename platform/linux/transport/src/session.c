#include "platform/linux/transport/src/internal.h"

static uint64_t backoff(const Transport *transport) {
    uint64_t delay = transport->retry_first;
    for (uint32_t i = 1; i < transport->status.failures && delay < transport->retry_cap; i++) {
        delay += delay;
    }
    return delay < transport->retry_cap ? delay : transport->retry_cap;
}

static void session_reset(Transport *transport) {
    if (!transport->reset_pending || !protocol_close_surfaces(&transport->protocol)) {
        return;
    }
    uint32_t length = 0;
    const uint8_t *lines = protocol_json(&transport->protocol, &length);
    for (uint32_t i = 0; i < length; i++) {
        transport->status.lines_dropped += lines[i] == '\n' ? 1 : 0;
    }
    protocol_json_drained(&transport->protocol, length);
    transport->owner = link_none;
    transport->reset_pending = false;
}

void session_failed(Transport *transport, uint32_t error, uint64_t now) {
    feed_release(transport, &transport->stream);
    feed_release(transport, &transport->action);
    transport->status.http_status = transport->stream.status;
    link_reset(&transport->stream, link_stream);
    link_reset(&transport->action, link_action);
    transport->status.error = error;
    transport->status.failures++;
    transport->status.state = transport_state_waiting;
    transport->status.retry_at = now + backoff(transport);
    transport->reset_pending = true;
    session_reset(transport);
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
    session_reset(transport);
    if (status->state == transport_state_waiting && now >= status->retry_at && !transport->reset_pending) {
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
    transport->status.failures = 0;
    transport->status.sessions++;
}

void session_ended(Transport *transport) {
    feed_release(transport, &transport->stream);
    link_reset(&transport->stream, link_stream);
    transport->status.state = transport_state_ended;
}
