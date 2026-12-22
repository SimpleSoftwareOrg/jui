#include <string.h>

#include "platform/linux/transport/src/internal.h"

enum {
    url_cap = transport_host_bytes + transport_path_bytes,
    http_prefix_length = 7,
    ws_prefix_length = 5,
    unix_prefix_length = 5,
    port_max = 65535,
    decimal = 10,
    delete_byte = 127
};

static const uint8_t http_prefix[] = "http://";
static const uint8_t ws_prefix[] = "ws://";
static const uint8_t unix_prefix[] = "unix:";
static const uint8_t default_port[] = "80";
static const uint8_t root_path[] = "/";

static uint32_t text_length(const uint8_t *bytes) {
    uint32_t length = 0;
    while (length <= url_cap && bytes[length] != 0) {
        length++;
    }
    return length;
}

static uint32_t find_byte(const uint8_t *bytes, uint32_t start, uint32_t length, uint8_t wanted) {
    uint32_t place = start;
    while (place < length && bytes[place] != wanted) {
        place++;
    }
    return place;
}

static uint32_t scheme_of(const uint8_t *bytes, uint32_t length, uint32_t *skip) {
    if (length >= http_prefix_length && memcmp(bytes, http_prefix, http_prefix_length) == 0) {
        *skip = http_prefix_length;
        return transport_scheme_http;
    }
    if (length >= ws_prefix_length && memcmp(bytes, ws_prefix, ws_prefix_length) == 0) {
        *skip = ws_prefix_length;
        return transport_scheme_ws;
    }
    if (length >= unix_prefix_length && memcmp(bytes, unix_prefix, unix_prefix_length) == 0) {
        *skip = unix_prefix_length;
        return transport_scheme_unix;
    }
    return transport_scheme_none;
}

static bool copy_text(uint8_t *out, uint32_t capacity, const uint8_t *bytes, uint32_t length) {
    if (length >= capacity) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (bytes[i] <= ' ' || bytes[i] == delete_byte) {
            return false;
        }
    }
    memcpy(out, bytes, length);
    out[length] = 0;
    return true;
}

static bool parse_port(TransportUrl *url, const uint8_t *bytes, uint32_t length) {
    uint32_t value = 0;
    if (length == 0 || length >= transport_port_bytes) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        uint32_t digit = bytes[i];
        if (bytes[i] < '0' || bytes[i] > '9') {
            return false;
        }
        value = value * decimal + digit - '0';
    }
    return value > 0 && value <= port_max && copy_text(url->port, transport_port_bytes, bytes, length);
}

static uint32_t host_span(const uint8_t *bytes, uint32_t length, uint32_t *start) {
    if (bytes[0] != '[') {
        *start = 0;
        return find_byte(bytes, 0, length, ':');
    }
    *start = 1;
    uint32_t close = find_byte(bytes, 0, length, ']');
    return close < length ? close : 0;
}

static bool parse_authority(TransportUrl *url, const uint8_t *bytes, uint32_t length) {
    if (length == 0 || find_byte(bytes, 0, length, '@') < length || !copy_text(url->authority, transport_host_bytes, bytes, length)) {
        return false;
    }
    url->authority_length = length;
    uint32_t start = 0;
    uint32_t end = host_span(bytes, length, &start);
    if (end <= start || !copy_text(url->host, transport_host_bytes, bytes + start, end - start)) {
        return false;
    }
    uint32_t rest = end + start;
    if (rest == length) {
        return copy_text(url->port, transport_port_bytes, default_port, sizeof default_port - 1);
    }
    return bytes[rest] == ':' && parse_port(url, bytes + rest + 1, length - rest - 1);
}

static bool parse_path(TransportUrl *url, const uint8_t *bytes, uint32_t length) {
    const uint8_t *path = length == 0 ? root_path : bytes;
    uint32_t used = length == 0 ? 1 : length;
    url->path_length = used;
    return copy_text(url->path, transport_path_bytes, path, used);
}

static bool parse_unix_path(TransportUrl *url, const uint8_t *bytes, uint32_t length, uint32_t *error) {
    bool valid = length > 0 && length <= transport_unix_path_max && bytes[0] == '/';
    url->path_length = valid ? length : 0;
    if (!valid || !copy_text(url->path, transport_path_bytes, bytes, length)) {
        *error = transport_error_path;
        return false;
    }
    return true;
}

bool url_parse(TransportUrl *url, const char *text, uint32_t *error) {
    const void *view = text;
    const uint8_t *bytes = view;
    memset(url, 0, sizeof *url);
    *error = transport_error_none;
    if (text == NULL) {
        return false;
    }
    uint32_t length = text_length(bytes);
    uint32_t skip = 0;
    uint32_t scheme = scheme_of(bytes, length, &skip);
    if (scheme == transport_scheme_unix) {
        bool parsed = parse_unix_path(url, bytes + skip, length - skip, error);
        url->scheme = parsed ? scheme : transport_scheme_none;
        return parsed;
    }
    uint32_t slash = find_byte(bytes, skip, length, '/');
    bool parsed = scheme != transport_scheme_none && length <= url_cap && parse_authority(url, bytes + skip, slash - skip) &&
                  parse_path(url, bytes + slash, length - slash);
    url->scheme = parsed ? scheme : transport_scheme_none;
    return parsed;
}
