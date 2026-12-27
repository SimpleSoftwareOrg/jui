#include <stddef.h>
#include <string.h>

#include "platform/linux/transport/src/internal.h"
#include "rt/conv.h"

static const uint8_t newline[] = "\n";

void link_reset(TransportLink *link, uint32_t role) {
    socket_close(link);
    memset(link, 0, offsetof(TransportLink, input));
    link->socket = -1;
    link->role = role;
    link->last_byte = '\n';
}

uint32_t link_available(const TransportLink *link) {
    return link->in_used - link->in_start;
}

const uint8_t *link_cursor(const TransportLink *link) {
    return link->input + link->in_start;
}

void link_consume(TransportLink *link, uint32_t length) {
    link->in_start += length;
}

uint32_t link_out_room(TransportLink *link) {
    if (link->out_sent > 0) {
        memmove(link->out, link->out + link->out_sent, link->out_used - link->out_sent);
        link->out_used -= link->out_sent;
        link->out_sent = 0;
    }
    return transport_out_bytes - link->out_used;
}

bool link_append(TransportLink *link, const void *bytes, uint32_t length) {
    if (link_out_room(link) < length) {
        return false;
    }
    memcpy(link->out + link->out_used, bytes, length);
    link->out_used += length;
    return true;
}

uint32_t feed_bytes(Transport *transport, TransportLink *link, const uint8_t *bytes, uint32_t length) {
    if (length == 0) {
        return 0;
    }
    bool blocked = transport->reset_pending || (transport->owner != link_none && transport->owner != link->role);
    if (blocked) {
        link->stalled = true;
        return 0;
    }
    transport->protocol.json.answering = link->role == link_action;
    uint32_t fed = protocol_feed(&transport->protocol, bytes, length);
    if (fed > 0) {
        link->last_byte = bytes[fed - 1];
        if (link->role == link_stream) {
            transport->status.failures = 0;
        }
    }
    link->stalled = fed < length;
    transport->owner = protocol_idle(&transport->protocol) ? link_none : link->role;
    return fed;
}

uint32_t feed_link(Transport *transport, TransportLink *link, uint64_t limit) {
    uint32_t available = link_available(link);
    uint64_t wanted = limit < available ? limit : available;
    uint32_t length = 0;
    if (conv_u64_to_u32(wanted, &length) != CONV_OK) {
        return 0;
    }
    uint32_t fed = feed_bytes(transport, link, link_cursor(link), length);
    link_consume(link, fed);
    return fed;
}

bool feed_newline(Transport *transport, TransportLink *link) {
    if (link->newline_pending && link->last_byte == '\n') {
        link->newline_pending = false;
    }
    if (link->newline_pending && feed_bytes(transport, link, newline, 1) == 1) {
        link->newline_pending = false;
    }
    return !link->newline_pending;
}

void feed_release(Transport *transport, const TransportLink *link) {
    if (transport->owner == link->role) {
        protocol_discard(&transport->protocol);
        transport->owner = link_none;
    }
}
