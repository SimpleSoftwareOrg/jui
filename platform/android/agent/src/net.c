#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "platform/android/agent/src/internal.h"
#include "platform/android/fetch/fetch.h"

enum net_constants { net_timeout_seconds = 4, net_decimal = 10, net_port_limit = 65535, net_status_ok = 200 };

static const char *const json_type = "application/json";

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

static bool server_address(const struct agent_call *call, struct sockaddr_in *address) {
    char host[agent_name_bytes];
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

static bool send_pieces(int descriptor, const struct agent_call *call) {
    bool sent = true;
    for (uint32_t index = 0; sent && index < call->upload_count; index++) {
        sent = send_all(descriptor, call->uploads[index].bytes, call->uploads[index].length);
    }
    return sent;
}

static uint32_t receive_all(struct agent_call *call, int descriptor) {
    uint32_t used = 0;
    while (used < agent_reply_bytes) {
        ssize_t count = recv(descriptor, call->reply + used, agent_reply_bytes - used, 0);
        if (count == 0) {
            return used;
        }
        if (count < 0) {
            return 0;
        }
        used += (uint32_t)count;
    }
    return 0;
}

static uint32_t exchange(struct agent_call *call, const struct sockaddr_in *address) {
    int descriptor = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (descriptor < 0) {
        return 0;
    }
    const void *target = address;
    bool sent = set_timeouts(descriptor) && connect(descriptor, target, sizeof *address) == 0 &&
                send_all(descriptor, call->request, call->request_length) && send_pieces(descriptor, call);
    uint32_t received = sent ? receive_all(call, descriptor) : 0;
    bool closed = close(descriptor) == 0;
    return closed ? received : 0;
}

static bool failed(AgentReport *report, uint32_t failure) {
    report->failures++;
    report->failure = failure;
    return false;
}

bool agent_call_format(struct agent_call *call, uint32_t method, const char *path, const AgentBody *body) {
    struct fetch_request request = {method, call->server, path, method == fetch_post ? json_type : NULL, body->bytes, body->length};
    struct fetch_buffer out = {call->request, agent_request_bytes, 0};
    call->request_length = 0;
    call->upload_count = 0;
    if (!fetch_format(&request, &out)) {
        return false;
    }
    call->request_length = out.used;
    return true;
}

bool agent_call_upload(struct agent_call *call, const char *path, const AgentBody *pieces, uint32_t count) {
    uint32_t length = 0;
    call->upload_count = 0;
    for (uint32_t index = 0; index < count && index < agent_upload_pieces; index++) {
        call->uploads[index] = pieces[index];
        length += pieces[index].length;
    }
    int written = snprintf((char *)call->request, agent_request_bytes,
                           "POST %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nContent-Type: application/octet-stream\r\nContent-Length: %u\r\n\r\n",
                           path, call->server, length);
    bool fits = count <= agent_upload_pieces && written > 0 && written < agent_request_bytes && strpbrk(path, "\r\n") == NULL;
    call->request_length = fits ? (uint32_t)written : 0u;
    call->upload_count = fits ? count : 0u;
    return fits;
}

bool agent_call_run(struct agent_call *call, AgentBody *body, AgentReport *report) {
    struct sockaddr_in address;
    *body = (AgentBody){NULL, 0};
    if (call->request_length == 0 || !server_address(call, &address)) {
        return failed(report, agent_failure_address);
    }
    uint32_t received = exchange(call, &address);
    if (received == 0) {
        return failed(report, agent_failure_unreachable);
    }
    struct fetch_response response = {0};
    report->verdict = fetch_parse(call->reply, received, &response);
    report->status = response.status;
    if (report->verdict != fetch_complete || response.status != net_status_ok) {
        return failed(report, agent_failure_reply);
    }
    *body = (AgentBody){call->reply + response.body_offset, response.body_length};
    return true;
}
