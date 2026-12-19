#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "internal.h"
#include "platform/android/fetch/fetch.h"

enum net_constants { net_timeout_seconds = 4, net_decimal = 10, net_port_limit = 65535, net_status_ok = 200 };

static const char *const server_property = "debug.jui.server";
static const char *const server_default = "10.0.2.2:8040";
static const char *const json_type = "application/json";

static struct android_call font_call;

static bool read_port(const char *text, uint16_t *port) {
    uint32_t value = 0;
    for (const char *cursor = text; *cursor != 0; cursor++) {
        uint8_t digit = (uint8_t)*cursor;
        if (digit < (uint8_t)'0' || digit > (uint8_t)'9' || value > net_port_limit) {
            return false;
        }
        value = value * net_decimal + (uint32_t)(digit - (uint8_t)'0');
    }
    *port = (uint16_t)value;
    return text[0] != 0 && value > 0 && value <= net_port_limit;
}

static bool server_address(struct android_call *call, struct sockaddr_in *address) {
    char host[android_property_bytes];
    if (!android_property_text(server_property, call->server, sizeof call->server)) {
        memcpy(call->server, server_default, strlen(server_default) + 1);
    }
    memcpy(host, call->server, sizeof host);
    char *colon = strchr(host, ':');
    uint16_t port = 0;
    if (colon == NULL || !read_port(colon + 1, &port)) {
        return false;
    }
    *colon = 0;
    *address = (struct sockaddr_in){.sin_family = AF_INET, .sin_port = htons(port)};
    return inet_pton(AF_INET, host, &address->sin_addr) == 1;
}

static bool set_timeouts(int descriptor) {
    struct timeval timeout = {net_timeout_seconds, 0};
    return setsockopt(descriptor, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0 &&
           setsockopt(descriptor, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout) == 0;
}

static bool send_all(int descriptor, const uint8_t *bytes, uint32_t length) {
    uint32_t sent = 0;
    while (sent < length) {
        ssize_t count = send(descriptor, bytes + sent, length - sent, MSG_NOSIGNAL);
        if (count <= 0) {
            return false;
        }
        sent += (uint32_t)count;
    }
    return true;
}

static uint32_t receive_all(struct android_call *call, int descriptor) {
    uint32_t used = 0;
    while (used < android_reply_bytes) {
        ssize_t count = recv(descriptor, call->reply + used, android_reply_bytes - used, 0);
        if (count == 0) {
            return used;
        }
        if (count < 0) {
            return 0;
        }
        used += (uint32_t)count;
    }
    android_note("reply too large, bytes", used, android_reply_bytes);
    return 0;
}

static uint32_t exchange(struct android_call *call, const struct sockaddr_in *address, uint32_t request_length) {
    int descriptor = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (descriptor < 0) {
        return 0;
    }
    const void *target = address;
    bool sent = set_timeouts(descriptor) && connect(descriptor, target, sizeof *address) == 0 &&
                send_all(descriptor, call->request, request_length);
    uint32_t received = sent ? receive_all(call, descriptor) : 0;
    if (close(descriptor) != 0) {
        android_note("socket close failed", 0, 0);
    }
    return received;
}

static bool body_of(struct android_call *call, uint32_t received, struct android_body *body) {
    struct fetch_response response;
    uint32_t verdict = fetch_parse(call->reply, received, &response);
    if (verdict != fetch_complete || response.status != net_status_ok) {
        android_note("reply refused, verdict and status", verdict, response.status);
        return false;
    }
    body->bytes = call->reply + response.body_offset;
    body->length = response.body_length;
    return true;
}

bool android_exchange(struct android_call *call, uint32_t method, const char *path, struct android_body *body) {
    struct sockaddr_in address;
    if (!server_address(call, &address)) {
        android_note_text("server address unusable", (const uint8_t *)call->server, (uint32_t)strlen(call->server), 0);
        return false;
    }
    struct fetch_request request = {method, call->server, path, method == fetch_post ? json_type : NULL, body->bytes, body->length};
    struct fetch_buffer out = {call->request, android_request_bytes, 0};
    if (!fetch_format(&request, &out)) {
        return false;
    }
    uint32_t received = exchange(call, &address, out.used);
    if (received == 0) {
        android_note_text("server unreachable", (const uint8_t *)call->server, (uint32_t)strlen(call->server), 0);
        return false;
    }
    return body_of(call, received, body);
}

bool android_fetch(const char *path, struct android_body *body) {
    *body = (struct android_body){NULL, 0};
    return android_exchange(&font_call, fetch_get, path, body);
}
