#include <string.h>

#include "platform/linux/transport/src/internal.h"

enum {
    default_retry_first = 250000,
    default_retry_cap = 8000000,
    default_open_timeout = 5000000
};

static const char *const error_names[transport_error_count] = {
    "none", "resolve", "connect", "socket", "closed", "timeout", "status", "head", "body", "handshake", "frame", "random", "path"};

static uint64_t or_default(uint64_t value, uint64_t fallback) {
    return value == 0 ? fallback : value;
}

static bool action_url_fits(Transport *transport, const char *text) {
    bool absent = text == NULL || text[0] == 0;
    uint32_t ignored = transport_error_none;
    bool parsed = !absent && url_parse(&transport->action_url, text, &ignored);
    if (!parsed) {
        memset(&transport->action_url, 0, sizeof transport->action_url);
    }
    return absent || (parsed && transport->action_url.scheme == transport_scheme_http);
}

bool transport_open(Transport *transport, const TransportConfig *config) {
    memset(&transport->status, 0, sizeof transport->status);
    transport->stream.socket = -1;
    transport->action.socket = -1;
    link_reset(&transport->stream, link_stream);
    link_reset(&transport->action, link_action);
    transport->retry_first = or_default(config->retry_first_microseconds, default_retry_first);
    transport->retry_cap = or_default(config->retry_cap_microseconds, default_retry_cap);
    transport->open_timeout = or_default(config->open_timeout_microseconds, default_open_timeout);
    transport->owner = link_none;
    transport->random_used = transport_random_bytes;
    transport->reset_pending = false;
    transport->act_lost = false;
    transport->pending_delete.state = transport_delete_state_none;
    transport->pending_delete.length = 0;
    protocol_open(&transport->protocol, &config->protocol);
    uint32_t error = transport_error_none;
    bool stream = url_parse(&transport->stream_url, config->stream_url, &error);
    bool action = action_url_fits(transport, config->action_url);
    transport->status.error = error;
    transport->status.state = stream && action ? transport_state_waiting : transport_state_ended;
    return stream && action;
}

bool transport_number_presses(Transport *transport) {
    uint8_t bytes[sizeof(uint64_t)];
    uint64_t number = 0;
    if (!random_fill(transport, bytes, sizeof bytes)) {
        return false;
    }
    memcpy(&number, bytes, sizeof number);
    protocol_press_session(&transport->protocol, number);
    return number != 0;
}

void transport_close(Transport *transport) {
    link_reset(&transport->stream, link_stream);
    link_reset(&transport->action, link_action);
    transport->pending_delete.state = transport_delete_state_none;
    transport->pending_delete.length = 0;
    transport->reset_pending = false;
    transport->act_lost = false;
    transport->status.state = transport_state_ended;
}

static uint32_t lines_process(Transport *transport, TransportLink *link) {
    uint32_t fed = feed_link(transport, link, UINT64_MAX);
    while (fed > 0 && link_available(link) > 0 && !link->stalled) {
        fed = feed_link(transport, link, UINT64_MAX);
    }
    return transport_error_none;
}

static uint32_t link_work(Transport *transport, TransportLink *link) {
    switch (link->phase) {
    case phase_head:
        return http_head(link);
    case phase_body:
        return body_process(transport, link);
    case phase_frames:
        return frames_process(transport, link);
    case phase_lines:
        return lines_process(transport, link);
    default:
        return transport_error_none;
    }
}

static void compact_outbox(ProtocolOutbox *outbox, uint32_t waiting) {
    if (outbox->drained == 0) {
        return;
    }
    uint8_t *bytes = (uint8_t *)outbox->words;
    memmove(bytes, bytes + outbox->drained, waiting);
    outbox->drained = 0;
    outbox->committed = waiting;
    outbox->used = waiting;
}

static bool append_delete(Transport *transport) {
    Protocol *protocol = &transport->protocol;
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t length = transport->pending_delete.length;
    if (!protocol_idle(protocol) || outbox->open || protocol->message.active || outbox->used != outbox->committed) {
        return false;
    }
    uint32_t waiting = outbox->committed - outbox->drained;
    if (waiting > protocol_record_outbox_bytes || length > protocol_record_outbox_bytes - waiting) {
        return false;
    }
    compact_outbox(outbox, waiting);
    memcpy((uint8_t *)outbox->words + waiting, transport->pending_delete.bytes, length);
    outbox->used = waiting + length;
    outbox->committed = waiting + length;
    transport->pending_delete.state = transport_delete_state_none;
    transport->pending_delete.length = 0;
    transport->reset_pending = false;
    return true;
}

static uint32_t link_process(Transport *transport, TransportLink *link) {
    uint32_t before = link->phase;
    link->stalled = false;
    uint32_t error = link_work(transport, link);
    if (error == transport_error_none && before == phase_head && link->phase != phase_head) {
        if (link->role == link_stream) {
            session_opened(transport);
        }
        error = link_work(transport, link);
    }
    bool held = link->role == link_stream && transport->pending_delete.state == transport_delete_state_held;
    bool waiting = link_available(link) > 0;
    if (error == transport_error_none && held && waiting && link->stalled && append_delete(transport)) {
        link->stalled = false;
        error = link_work(transport, link);
    }
    return error;
}

static bool link_receives(const Transport *transport, const TransportLink *link) {
    bool open = !link->eof && link->phase > phase_connecting && link->phase != phase_done;
    bool waiting = link->role == link_stream && transport->reset_pending && link_available(link) == 0;
    return open && (!link->stalled || waiting);
}

static uint32_t link_exchange(Transport *transport, TransportLink *link) {
    uint32_t error = link_process(transport, link);
    bool more = true;
    for (uint32_t round = 0; error == transport_error_none && more && round < receive_rounds && link_receives(transport, link); round++) {
        uint32_t before = link_available(link);
        error = socket_receive(link);
        more = link_available(link) != before || link->eof;
        if (error == transport_error_none && more) {
            error = link_process(transport, link);
        }
    }
    return error;
}

static uint32_t link_traffic(Transport *transport, TransportLink *link) {
    uint32_t error = socket_flush(link);
    if (error == transport_error_none) {
        error = link_exchange(transport, link);
    }
    if (error == transport_error_none) {
        error = socket_flush(link);
    }
    return error;
}

static uint32_t link_next_phase(const Transport *transport, const TransportLink *link) {
    bool raw = link->role == link_stream && transport->stream_url.scheme == transport_scheme_unix;
    return raw ? phase_lines : phase_head;
}

static uint32_t link_step(Transport *transport, TransportLink *link) {
    uint32_t before = link->phase;
    uint32_t error = before == phase_connecting ? socket_finish_connect(link, link_next_phase(transport, link)) : transport_error_none;
    if (error == transport_error_none && before == phase_connecting && link->phase == phase_lines) {
        session_opened(transport);
    }
    if (error == transport_error_none && link->phase > phase_connecting) {
        error = link_traffic(transport, link);
    }
    bool cut = link->eof && link->phase != phase_done && !link->stalled;
    return error == transport_error_none && cut ? transport_error_closed : error;
}

static void step_link(Transport *transport, TransportLink *link, uint64_t now) {
    if (link->phase == phase_idle) {
        return;
    }
    uint32_t error = link_step(transport, link);
    bool stream = link->role == link_stream;
    if (error != transport_error_none && stream) {
        session_failed(transport, error, now);
    } else if (error != transport_error_none) {
        actions_failed(transport);
    } else if (link->phase == phase_done && stream) {
        session_ended(transport);
    } else if (link->phase == phase_done) {
        actions_finished(transport);
    }
}

void transport_step(Transport *transport, uint64_t now) {
    session_step(transport, now);
    actions_step(transport, now);
    step_link(transport, &transport->stream, now);
    step_link(transport, &transport->action, now);
    if (transport->act_lost && protocol_act_lost(&transport->protocol)) {
        transport->act_lost = false;
    }
}

static bool link_events(const Transport *transport, const TransportLink *link, struct pollfd *descriptor) {
    if (link->socket < 0) {
        return false;
    }
    bool writing = link->phase == phase_connecting || link->out_used > link->out_sent;
    short events = (writing ? POLLOUT : 0) | (link_receives(transport, link) ? POLLIN : 0);
    *descriptor = (struct pollfd){link->socket, events, 0};
    return true;
}

uint32_t transport_descriptors(const Transport *transport, struct pollfd *descriptors, uint32_t capacity) {
    uint32_t count = 0;
    if (count < capacity && link_events(transport, &transport->stream, descriptors + count)) {
        count++;
    }
    if (count < capacity && link_events(transport, &transport->action, descriptors + count)) {
        count++;
    }
    return count;
}

static uint64_t earlier(uint64_t first, uint64_t second) {
    return first < second ? first : second;
}

static uint64_t records_due(const Transport *transport) {
    uint32_t length = 0;
    (void)transport_records(transport, &length);
    return length > 0 ? 0 : UINT64_MAX;
}

uint64_t transport_wake_at(const Transport *transport) {
    uint64_t due = records_due(transport);
    uint32_t state = transport->status.state;
    uint32_t action = transport->action.phase;
    if (state == transport_state_waiting) {
        due = transport->status.retry_at;
    }
    if (state == transport_state_connecting) {
        due = transport->stream.started_at + transport->open_timeout;
    }
    if (action == phase_connecting || action == phase_head) {
        due = earlier(due, transport->action.started_at + transport->open_timeout);
    }
    uint32_t pending = transport->pending_delete.state;
    bool deleting = pending != transport_delete_state_none || transport->reset_pending;
    bool buffered = link_available(&transport->stream) > 0;
    bool retry = transport->reset_pending || (deleting && transport->stream.stalled);
    if (state == transport_state_open && deleting && (pending == transport_delete_state_closing || (buffered && retry))) {
        due = 0;
    }
    return due;
}

const uint8_t *transport_records(const Transport *transport, uint32_t *length) {
    return protocol_records(&transport->protocol, length);
}

void transport_records_drained(Transport *transport, uint32_t length) {
    protocol_records_drained(&transport->protocol, length);
}

uint32_t transport_send(Transport *transport, const uint8_t *records, uint32_t length) {
    return protocol_receive(&transport->protocol, records, length);
}

const TransportStatus *transport_status(const Transport *transport) {
    return &transport->status;
}

bool transport_delete_held(const Transport *transport) {
    return transport->pending_delete.state != transport_delete_state_none;
}

const char *transport_error_name(uint32_t error) {
    return error < transport_error_count ? error_names[error] : "unknown";
}
