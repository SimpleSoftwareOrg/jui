#include <stddef.h>

#include "platform/linux/transport/src/internal.h"

static uint32_t next_line(const Transport *transport, const uint8_t **bytes) {
    uint32_t length = 0;
    *bytes = protocol_json(&transport->protocol, &length);
    for (uint32_t i = 0; i < length; i++) {
        if ((*bytes)[i] == '\n') {
            return i + 1;
        }
    }
    return 0;
}

static bool drop_lines(Transport *transport) {
    const uint8_t *bytes = NULL;
    uint32_t length = next_line(transport, &bytes);
    bool dropped = length > 0;
    while (length > 0) {
        protocol_json_drained(&transport->protocol, length);
        transport->status.lines_dropped++;
        length = next_line(transport, &bytes);
    }
    return dropped;
}

static void frame_lines(Transport *transport) {
    const uint8_t *bytes = NULL;
    uint32_t length = next_line(transport, &bytes);
    while (length > 0 && frame_write(transport, opcode_text, bytes, length - 1)) {
        protocol_json_drained(&transport->protocol, length);
        transport->status.actions_sent++;
        length = next_line(transport, &bytes);
    }
}

static void send_lines(Transport *transport) {
    const uint8_t *bytes = NULL;
    uint32_t length = next_line(transport, &bytes);
    while (length > 0 && link_append(&transport->stream, bytes, length)) {
        protocol_json_drained(&transport->protocol, length);
        transport->status.actions_sent++;
        length = next_line(transport, &bytes);
    }
}

static void post_next(Transport *transport, uint64_t now) {
    TransportLink *action = &transport->action;
    const uint8_t *bytes = NULL;
    uint32_t length = next_line(transport, &bytes);
    if (length == 0 || action->phase != phase_idle || transport->reset_pending) {
        return;
    }
    link_reset(action, link_action);
    action->started_at = now;
    bool started = socket_open(action, &transport->action_url) == transport_error_none &&
                   http_post(action, &transport->action_url, bytes, length);
    protocol_json_drained(&transport->protocol, length);
    if (!started) {
        actions_failed(transport);
    }
}

static bool action_late(const Transport *transport, uint64_t now) {
    const TransportLink *action = &transport->action;
    bool opening = action->phase == phase_connecting || action->phase == phase_head;
    return opening && now >= action->started_at + transport->open_timeout;
}

void actions_step(Transport *transport, uint64_t now) {
    uint32_t state = transport->status.state;
    uint32_t scheme = transport->stream_url.scheme;
    if (scheme == transport_scheme_ws || scheme == transport_scheme_unix) {
        if (state == transport_state_open && scheme == transport_scheme_ws) {
            frame_lines(transport);
        } else if (state == transport_state_open) {
            send_lines(transport);
        } else if (state == transport_state_ended && drop_lines(transport)) {
            transport->act_lost = true;
        }
        return;
    }
    if (transport->action_url.scheme == transport_scheme_none) {
        (void)drop_lines(transport);
        return;
    }
    if (action_late(transport, now)) {
        actions_failed(transport);
    }
    post_next(transport, now);
}

void actions_failed(Transport *transport) {
    feed_release(transport, &transport->action);
    link_reset(&transport->action, link_action);
    transport->status.actions_failed++;
    transport->act_lost = true;
}

void actions_finished(Transport *transport) {
    feed_release(transport, &transport->action);
    link_reset(&transport->action, link_action);
    transport->status.actions_sent++;
}
