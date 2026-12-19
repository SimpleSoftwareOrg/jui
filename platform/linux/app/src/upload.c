#define _GNU_SOURCE 1

#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "app.h"

enum { host_bytes = 256, head_bytes = 1024, answer_bytes = 64, timeout_seconds = 5, http_ok_low = 200, http_ok_high = 299 };

struct upload_target {
    char host[host_bytes];
    char port[host_bytes];
    const char *path;
};

static bool parse_url(const char *url, struct upload_target *target) {
    static const char scheme[] = "http://";
    if (strncmp(url, scheme, sizeof scheme - 1) != 0) {
        return false;
    }
    const char *authority = url + sizeof scheme - 1;
    const char *slash = strchr(authority, '/');
    target->path = slash != NULL ? slash : "/";
    size_t length = slash != NULL ? (size_t)(slash - authority) : strlen(authority);
    const char *colon = memchr(authority, ':', length);
    size_t host_length = colon != NULL ? (size_t)(colon - authority) : length;
    size_t port_length = colon != NULL ? length - host_length - 1 : 2;
    if (host_length == 0 || host_length >= host_bytes || port_length >= host_bytes) {
        return false;
    }
    memcpy(target->host, authority, host_length);
    target->host[host_length] = 0;
    memcpy(target->port, colon != NULL ? colon + 1 : "80", port_length);
    target->port[port_length] = 0;
    return true;
}

static int connect_to(const struct upload_target *target) {
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM};
    struct addrinfo *found = NULL;
    if (getaddrinfo(target->host, target->port, &hints, &found) != 0) {
        return -1;
    }
    int link = socket(found->ai_family, found->ai_socktype | SOCK_CLOEXEC, found->ai_protocol);
    struct timeval limit = {timeout_seconds, 0};
    bool ready = link >= 0 && setsockopt(link, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit) == 0 &&
                 setsockopt(link, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit) == 0 && connect(link, found->ai_addr, found->ai_addrlen) == 0;
    freeaddrinfo(found);
    if (!ready && link >= 0) {
        close(link);
    }
    return ready ? link : -1;
}

static bool send_all(int link, const void *bytes, size_t length) {
    const uint8_t *cursor = bytes;
    while (length > 0) {
        ssize_t sent = send(link, cursor, length, MSG_NOSIGNAL);
        if (sent <= 0) {
            return false;
        }
        cursor += sent;
        length -= (size_t)sent;
    }
    return true;
}

static bool send_ring(int link, const JuiReplay *ring) {
    uint32_t first = ring->used < jui_replay_ring_bytes - ring->start ? ring->used : jui_replay_ring_bytes - ring->start;
    return send_all(link, &ring->header, sizeof ring->header) && send_all(link, ring->ring + ring->start, first) &&
           send_all(link, ring->ring, ring->used - first);
}

static uint32_t post(const struct upload_target *target, const JuiReplay *ring, uint32_t length) {
    int link = connect_to(target);
    if (link < 0) {
        return 0;
    }
    char head[head_bytes];
    int written = snprintf(head, sizeof head, "POST %s HTTP/1.1\r\nHost: %s:%s\r\nContent-Type: application/octet-stream\r\nContent-Length: %u\r\n"
                           "Connection: close\r\n\r\n", target->path, target->host, target->port, length);
    char answer[answer_bytes] = {0};
    bool sent = written > 0 && written < (int)sizeof head && send_all(link, head, (size_t)written) && send_ring(link, ring);
    ssize_t read = sent ? recv(link, answer, sizeof answer - 1, 0) : -1;
    close(link);
    unsigned status = 0;
    return read > 0 && sscanf(answer, "HTTP/1.%*u %u", &status) == 1 ? status : 0u;
}

bool app_upload_replay(const char *url) {
    struct upload_target target;
    if (url == NULL || !parse_url(url, &target)) {
        return false;
    }
    const JuiReplay *ring = driver_replay();
    uint32_t length = (uint32_t)sizeof ring->header + ring->used;
    uint32_t status = post(&target, ring, length);
    fprintf(stderr, "jui: replay ring of %u bytes to %s: HTTP %u\n", length, url, status);
    return status >= http_ok_low && status <= http_ok_high;
}
