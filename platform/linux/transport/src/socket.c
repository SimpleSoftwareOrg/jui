#define _GNU_SOURCE 1

#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <string.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "platform/linux/transport/src/internal.h"
#include "rt/conv.h"

static const int32_t enabled = 1;

static bool connect_to(TransportLink *link, const struct addrinfo *address) {
    link->socket = socket(address->ai_family, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP);
    if (link->socket < 0) {
        return false;
    }
    if (setsockopt(link->socket, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof enabled) != 0) {
        socket_close(link);
        return false;
    }
    if (connect(link->socket, address->ai_addr, address->ai_addrlen) != 0 && errno != EINPROGRESS) {
        socket_close(link);
        return false;
    }
    link->phase = phase_connecting;
    return true;
}

static uint32_t socket_open_unix(TransportLink *link, const TransportUrl *url) {
    struct sockaddr_un address;
    memset(&address, 0, sizeof address);
    if (url->path_length == 0 || url->path_length >= sizeof address.sun_path) {
        return transport_error_path;
    }
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, url->path, url->path_length);
    link->socket = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (link->socket < 0) {
        return transport_error_connect;
    }
    const void *view = &address;
    if (connect(link->socket, view, sizeof address) != 0 && errno != EINPROGRESS) {
        socket_close(link);
        return transport_error_connect;
    }
    link->phase = phase_connecting;
    return transport_error_none;
}

uint32_t socket_open(TransportLink *link, const TransportUrl *url) {
    if (url->scheme == transport_scheme_unix) {
        return socket_open_unix(link, url);
    }
    struct addrinfo hints;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_NUMERICSERV;
    struct addrinfo *found = NULL;
    const void *host = url->host;
    const void *port = url->port;
    if (getaddrinfo(host, port, &hints, &found) != 0 || found == NULL) {
        return transport_error_resolve;
    }
    bool connected = connect_to(link, found);
    freeaddrinfo(found);
    return connected ? transport_error_none : transport_error_connect;
}

uint32_t socket_finish_connect(TransportLink *link, uint32_t next_phase) {
    struct pollfd watched = {link->socket, POLLOUT, 0};
    if (poll(&watched, 1, 0) <= 0) {
        return transport_error_none;
    }
    int32_t failure = 0;
    socklen_t size = sizeof failure;
    if (getsockopt(link->socket, SOL_SOCKET, SO_ERROR, &failure, &size) != 0 || failure != 0) {
        return transport_error_connect;
    }
    link->phase = next_phase;
    return transport_error_none;
}

static void compact_in(TransportLink *link) {
    if (link->in_start == 0) {
        return;
    }
    memmove(link->input, link->input + link->in_start, link->in_used - link->in_start);
    link->in_used -= link->in_start;
    link->in_start = 0;
}

uint32_t socket_receive(TransportLink *link) {
    compact_in(link);
    uint32_t room = transport_in_bytes - link->in_used;
    if (room == 0 || link->eof) {
        return transport_error_none;
    }
    ssize_t got = recv(link->socket, link->input + link->in_used, room, MSG_DONTWAIT);
    if (got < 0) {
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? transport_error_none : transport_error_socket;
    }
    uint32_t length = 0;
    if (conv_i64_to_u32(got, &length) != CONV_OK) {
        return transport_error_socket;
    }
    link->in_used += length;
    link->eof = length == 0;
    return transport_error_none;
}

uint32_t socket_flush(TransportLink *link) {
    while (link->out_sent < link->out_used) {
        ssize_t sent = send(link->socket, link->out + link->out_sent, link->out_used - link->out_sent, MSG_DONTWAIT | MSG_NOSIGNAL);
        uint32_t length = 0;
        if (sent < 0) {
            return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? transport_error_none : transport_error_socket;
        }
        if (conv_i64_to_u32(sent, &length) != CONV_OK) {
            return transport_error_socket;
        }
        link->out_sent += length;
    }
    link->out_sent = 0;
    link->out_used = 0;
    return transport_error_none;
}

void socket_close(TransportLink *link) {
    int32_t handle = link->socket;
    link->socket = -1;
    if (handle >= 0 && close(handle) != 0) {
        link->eof = true;
    }
}

bool random_fill(Transport *transport, uint8_t *out, uint32_t length) {
    if (length > transport_random_bytes) {
        return false;
    }
    if (transport->random_used + length > transport_random_bytes) {
        if (getrandom(transport->random, transport_random_bytes, 0) != transport_random_bytes) {
            return false;
        }
        transport->random_used = 0;
    }
    memcpy(out, transport->random + transport->random_used, length);
    transport->random_used += length;
    return true;
}
