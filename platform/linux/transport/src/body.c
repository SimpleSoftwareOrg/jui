#include <string.h>

#include "platform/linux/transport/src/internal.h"

enum { chunk_line_cap = 256, hex_digit_cap = 15, hex_shift = 4, ten = 10, case_bit = 32, line_end_bytes = 2 };

static bool hex_value(uint8_t byte, uint64_t *value) {
    uint64_t code = byte | case_bit;
    if (byte >= '0' && byte <= '9') {
        *value = (*value << hex_shift) + byte - '0';
        return true;
    }
    if (code >= 'a' && code <= 'f') {
        *value = (*value << hex_shift) + code - 'a' + ten;
        return true;
    }
    return false;
}

static uint32_t line_length(const TransportLink *link) {
    const uint8_t *bytes = link_cursor(link);
    uint32_t available = link_available(link);
    for (uint32_t place = 0; place + 1 < available; place++) {
        if (bytes[place] == '\r' && bytes[place + 1] == '\n') {
            return place + line_end_bytes;
        }
    }
    return 0;
}

static void end_body(TransportLink *link, bool *progress) {
    link->ending = true;
    link->newline_pending = true;
    *progress = true;
}

static uint32_t chunk_header(TransportLink *link, bool *progress) {
    uint32_t length = line_length(link);
    if (length == 0) {
        return link_available(link) > chunk_line_cap ? transport_error_body : transport_error_none;
    }
    const uint8_t *bytes = link_cursor(link);
    uint64_t size = 0;
    uint32_t digits = 0;
    while (digits < hex_digit_cap && hex_value(bytes[digits], &size)) {
        digits++;
    }
    bool ended = bytes[digits] == ';' || bytes[digits] == '\r';
    if (digits == 0 || !ended) {
        return transport_error_body;
    }
    link_consume(link, length);
    link->left = size;
    link->chunk = size == 0 ? chunk_trailer : chunk_data;
    *progress = true;
    return transport_error_none;
}

static uint32_t chunk_end(TransportLink *link, bool *progress) {
    const uint8_t *bytes = link_cursor(link);
    if (link_available(link) < line_end_bytes) {
        return transport_error_none;
    }
    if (bytes[0] != '\r' || bytes[1] != '\n') {
        return transport_error_body;
    }
    link_consume(link, line_end_bytes);
    link->chunk = chunk_size;
    *progress = true;
    return transport_error_none;
}

static uint32_t chunk_trailers(TransportLink *link, bool *progress) {
    uint32_t length = line_length(link);
    if (length == 0) {
        return link_available(link) > chunk_line_cap ? transport_error_body : transport_error_none;
    }
    link_consume(link, length);
    if (length == line_end_bytes) {
        end_body(link, progress);
    }
    *progress = true;
    return transport_error_none;
}

static uint32_t chunk_payload(Transport *transport, TransportLink *link, bool *progress) {
    uint32_t fed = feed_link(transport, link, link->left);
    link->left -= fed;
    if (link->left == 0) {
        link->chunk = chunk_data_end;
    }
    *progress = fed > 0 || link->left == 0;
    return transport_error_none;
}

static uint32_t chunk_step(Transport *transport, TransportLink *link, bool *progress) {
    switch (link->chunk) {
    case chunk_size:
        return chunk_header(link, progress);
    case chunk_data:
        return chunk_payload(transport, link, progress);
    case chunk_data_end:
        return chunk_end(link, progress);
    default:
        return chunk_trailers(link, progress);
    }
}

static uint32_t plain_step(Transport *transport, TransportLink *link, bool *progress) {
    bool counted = link->body == body_length;
    if ((counted && link->left == 0) || (!counted && link->eof && link_available(link) == 0)) {
        end_body(link, progress);
        return transport_error_none;
    }
    uint32_t fed = feed_link(transport, link, counted ? link->left : UINT64_MAX);
    link->left -= counted ? fed : 0;
    *progress = fed > 0;
    return transport_error_none;
}

static uint32_t body_step(Transport *transport, TransportLink *link, bool *progress) {
    if (link->ending) {
        if (feed_newline(transport, link)) {
            link->phase = phase_done;
            *progress = true;
        }
        return transport_error_none;
    }
    if (link->body == body_chunked) {
        return chunk_step(transport, link, progress);
    }
    return plain_step(transport, link, progress);
}

uint32_t body_process(Transport *transport, TransportLink *link) {
    uint32_t error = transport_error_none;
    bool progress = true;
    while (error == transport_error_none && progress && link->phase == phase_body) {
        progress = false;
        error = body_step(transport, link, &progress);
    }
    return error;
}
