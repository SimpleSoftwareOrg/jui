#define _GNU_SOURCE 1

#include "platform/linux/transport/tests/server.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stddef.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "platform/linux/transport/transport.h"

static const char key_header[] = "Sec-WebSocket-Key: ";

bool server_open(TestServer *server) {
    memset(server, 0, offsetof(TestServer, request));
    server->peer = -1;
    server->listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    struct sockaddr_in address;
    memset(&address, 0, sizeof address);
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof address;
    const void *view = &address;
    void *place = &address;
    if (server->listener < 0 || bind(server->listener, view, sizeof address) != 0 || listen(server->listener, 8) != 0 ||
        getsockname(server->listener, place, &size) != 0) {
        return false;
    }
    server->port = ntohs(address.sin_port);
    return true;
}

bool server_open_unix(TestServer *server, const char *path) {
    memset(server, 0, offsetof(TestServer, request));
    server->peer = -1;
    server->listener = -1;
    struct sockaddr_un address;
    memset(&address, 0, sizeof address);
    size_t length = path == NULL ? 0 : strlen(path);
    if (length == 0 || length >= sizeof address.sun_path) {
        return false;
    }
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, path, length);
    server->listener = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    const void *view = &address;
    if (server->listener < 0 || bind(server->listener, view, sizeof address) != 0 || chmod(path, 0600) != 0 ||
        listen(server->listener, 8) != 0) {
        return false;
    }
    memcpy(server->unix_path, path, length + 1);
    return true;
}

void server_hang_up(TestServer *server) {
    if (server->peer >= 0) {
        close(server->peer);
    }
    server->peer = -1;
    server->hung_up = true;
}

void server_close(TestServer *server) {
    server_hang_up(server);
    if (server->listener >= 0) {
        close(server->listener);
    }
    server->listener = -1;
    if (server->unix_path[0] != 0) {
        (void)unlink(server->unix_path);
        server->unix_path[0] = 0;
    }
}

static void accept_peer(TestServer *server) {
    int fresh = accept4(server->listener, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (fresh < 0) {
        return;
    }
    server_hang_up(server);
    server->hung_up = false;
    static const int small = 16384;
    setsockopt(fresh, SOL_SOCKET, SO_SNDBUF, &small, sizeof small);
    server->peer = fresh;
    server->accepted++;
    server->used = 0;
    server->pending_left = 0;
}

void server_queue(TestServer *server, const void *bytes, uint32_t length) {
    server->pending = bytes;
    server->pending_left = length;
}

static void send_pending(TestServer *server) {
    while (server->peer >= 0 && server->pending_left > 0) {
        ssize_t wrote = send(server->peer, server->pending, server->pending_left, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (wrote <= 0) {
            return;
        }
        server->pending += wrote;
        server->pending_left -= (uint32_t)wrote;
    }
}

void server_poll(TestServer *server) {
    accept_peer(server);
    send_pending(server);
    while (server->peer >= 0 && server->used < server_request_bytes) {
        ssize_t got = recv(server->peer, server->request + server->used, server_request_bytes - server->used, MSG_DONTWAIT);
        if (got <= 0) {
            return;
        }
        server->used += (uint32_t)got;
    }
}

bool server_send(TestServer *server, const void *bytes, uint32_t length) {
    const uint8_t *data = bytes;
    uint32_t sent = 0;
    while (sent < length) {
        ssize_t wrote = send(server->peer, data + sent, length - sent, MSG_NOSIGNAL);
        if (wrote <= 0) {
            return false;
        }
        sent += (uint32_t)wrote;
    }
    return true;
}

bool server_say(TestServer *server, const char *text) {
    return server_send(server, text, (uint32_t)strlen(text));
}

uint32_t server_head_length(const TestServer *server) {
    for (uint32_t place = 0; place + 4 <= server->used; place++) {
        if (memcmp(server->request + place, "\r\n\r\n", 4) == 0) {
            return place + 4;
        }
    }
    return 0;
}

bool server_has(const TestServer *server, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    for (uint32_t place = 0; place + length <= server->used; place++) {
        if (memcmp(server->request + place, text, length) == 0) {
            return true;
        }
    }
    return false;
}

void server_take(TestServer *server, uint32_t length) {
    memmove(server->request, server->request + length, server->used - length);
    server->used -= length;
}

bool server_handshake(TestServer *server) {
    uint32_t head = server_head_length(server);
    uint32_t header = (uint32_t)strlen(key_header);
    uint8_t accept[transport_accept_bytes];
    for (uint32_t place = 0; place + header + transport_key_bytes <= head; place++) {
        if (memcmp(server->request + place, key_header, header) == 0) {
            transport_websocket_accept(server->request + place + header, accept);
            server_take(server, head);
            return server_say(server, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                                      "Sec-WebSocket-Accept: ") &&
                   server_send(server, accept, sizeof accept) && server_say(server, "\r\n\r\n");
        }
    }
    return false;
}

bool server_frame(TestServer *server, uint32_t opcode, bool final, const void *payload, uint32_t length) {
    uint8_t head[10];
    uint32_t size = 2;
    head[0] = (uint8_t)((final ? 0x80 : 0) | opcode);
    if (length < 126) {
        head[1] = (uint8_t)length;
    } else {
        head[1] = 126;
        head[2] = (uint8_t)(length >> 8);
        head[3] = (uint8_t)length;
        size = 4;
    }
    return server_send(server, head, size) && server_send(server, payload, length);
}

bool server_read_frame(TestServer *server, TestFrame *frame) {
    const uint8_t *bytes = server->request;
    if (server->used < 2) {
        return false;
    }
    uint32_t length = bytes[1] & 0x7f;
    uint32_t size = 2;
    if (length == 126) {
        length = (uint32_t)bytes[2] << 8 | bytes[3];
        size = 4;
    }
    frame->masked = (bytes[1] & 0x80) != 0;
    uint32_t mask_at = size;
    size += frame->masked ? 4 : 0;
    if (server->used < size + length || length > server_frame_bytes) {
        return false;
    }
    frame->opcode = bytes[0] & 0x0f;
    frame->final = (bytes[0] & 0x80) != 0;
    frame->length = length;
    for (uint32_t i = 0; i < length; i++) {
        frame->payload[i] = bytes[size + i] ^ (frame->masked ? bytes[mask_at + i % 4] : 0);
    }
    server_take(server, size + length);
    return true;
}
