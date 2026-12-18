#include <string.h>

#include "platform/linux/transport/src/internal.h"

enum {
    terminator_bytes = 4,
    line_end_bytes = 2,
    status_line_min = 13,
    status_digits = 3,
    status_start = 9,
    version_length = 7,
    switching = 101,
    success_first = 200,
    success_last = 299,
    no_content = 204,
    not_modified = 304,
    decimal = 10,
    case_bit = 32,
    length_limit_digits = 15,
    number_room = 24
};

typedef struct {
    uint32_t status;
    uint64_t length;
    bool has_length;
    bool chunked;
    bool accepted;
    bool upgrade;
    bool malformed;
} HeadFields;

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
} HeadText;

static const uint8_t terminator[] = "\r\n\r\n";
static const uint8_t version_prefix[] = "HTTP/1.";

static uint32_t text_size(const char *text) {
    const void *view = text;
    const uint8_t *bytes = view;
    uint32_t length = 0;
    while (bytes[length] != 0) {
        length++;
    }
    return length;
}

static bool put(TransportLink *link, const char *text) {
    return link_append(link, text, text_size(text));
}

static bool put_number(TransportLink *link, uint32_t value) {
    uint8_t digits[number_room];
    uint32_t count = 0;
    uint32_t rest = value;
    do {
        digits[number_room - 1 - count] = '0' + rest % decimal;
        rest /= decimal;
        count++;
    } while (rest > 0);
    return link_append(link, digits + number_room - count, count);
}

static bool put_start(TransportLink *link, const char *method, const TransportUrl *url) {
    bool fine = put(link, method) && link_append(link, url->path, url->path_length) && put(link, " HTTP/1.1\r\nHost: ");
    return fine && link_append(link, url->authority, url->authority_length) && put(link, "\r\n");
}

bool http_get(TransportLink *link, const TransportUrl *url) {
    link->websocket = false;
    return put_start(link, "GET ", url) && put(link, "Accept: application/jsonl\r\nConnection: close\r\n\r\n");
}

bool http_post(TransportLink *link, const TransportUrl *url, const uint8_t *body, uint32_t length) {
    link->websocket = false;
    bool fine = put_start(link, "POST ", url) && put(link, "Content-Type: application/json\r\nAccept: application/jsonl\r\n");
    fine = fine && put(link, "Content-Length: ") && put_number(link, length) && put(link, "\r\nConnection: close\r\n\r\n");
    return fine && link_append(link, body, length);
}

bool http_upgrade(Transport *transport, TransportLink *link, const TransportUrl *url) {
    uint8_t nonce[websocket_nonce_bytes];
    uint8_t key[transport_key_bytes];
    if (!random_fill(transport, nonce, sizeof nonce)) {
        return false;
    }
    base64_encode(nonce, sizeof nonce, key);
    transport_websocket_accept(key, link->accept);
    link->websocket = true;
    bool fine = put_start(link, "GET ", url) && put(link, "Upgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ");
    return fine && link_append(link, key, sizeof key) && put(link, "\r\nSec-WebSocket-Version: 13\r\n\r\n");
}

static uint32_t lower(uint8_t byte) {
    uint32_t code = byte;
    return byte >= 'A' && byte <= 'Z' ? code | case_bit : code;
}

static bool same_text(HeadText text, const char *expected) {
    const void *view = expected;
    const uint8_t *wanted = view;
    if (text.length != text_size(expected)) {
        return false;
    }
    for (uint32_t i = 0; i < text.length; i++) {
        if (lower(text.bytes[i]) != wanted[i]) {
            return false;
        }
    }
    return true;
}

static HeadText trimmed(const uint8_t *bytes, uint32_t length) {
    HeadText text = {bytes, length};
    while (text.length > 0 && (text.bytes[0] == ' ' || text.bytes[0] == '\t')) {
        text.bytes++;
        text.length--;
    }
    while (text.length > 0 && (text.bytes[text.length - 1] == ' ' || text.bytes[text.length - 1] == '\t')) {
        text.length--;
    }
    return text;
}

static void parse_length(HeadFields *fields, HeadText value) {
    uint64_t length = 0;
    fields->malformed = fields->malformed || value.length == 0 || value.length > length_limit_digits || fields->has_length;
    for (uint32_t i = 0; i < value.length && !fields->malformed; i++) {
        uint64_t digit = value.bytes[i];
        fields->malformed = value.bytes[i] < '0' || value.bytes[i] > '9';
        length = length * decimal + digit - '0';
    }
    fields->length = length;
    fields->has_length = true;
}

static void parse_field(HeadFields *fields, HeadText name, HeadText value, const uint8_t *accept) {
    if (same_text(name, "content-length")) {
        parse_length(fields, value);
    } else if (same_text(name, "transfer-encoding")) {
        fields->chunked = same_text(value, "chunked");
        fields->malformed = fields->malformed || !fields->chunked;
    } else if (same_text(name, "sec-websocket-accept")) {
        fields->accepted = value.length == transport_accept_bytes && memcmp(value.bytes, accept, transport_accept_bytes) == 0;
    } else if (same_text(name, "upgrade")) {
        fields->upgrade = same_text(value, "websocket");
    }
}

static uint32_t line_end(const uint8_t *bytes, uint32_t start, uint32_t end) {
    uint32_t place = start;
    while (place + 1 < end && (bytes[place] != '\r' || bytes[place + 1] != '\n')) {
        place++;
    }
    return place;
}

static uint32_t find_colon(const uint8_t *bytes, uint32_t length) {
    uint32_t place = 0;
    while (place < length && bytes[place] != ':') {
        place++;
    }
    return place;
}

static void parse_fields(const uint8_t *bytes, uint32_t end, HeadFields *fields, const uint8_t *accept) {
    uint32_t place = line_end(bytes, 0, end) + line_end_bytes;
    while (place + line_end_bytes < end) {
        uint32_t stop = line_end(bytes, place, end);
        uint32_t colon = find_colon(bytes + place, stop - place);
        fields->malformed = fields->malformed || colon == 0 || colon == stop - place;
        HeadText name = {bytes + place, colon};
        HeadText value = trimmed(bytes + place + colon + 1, colon < stop - place ? stop - place - colon - 1 : 0);
        parse_field(fields, name, value, accept);
        place = stop + line_end_bytes;
    }
}

static bool parse_status(const uint8_t *bytes, uint32_t end, HeadFields *fields) {
    if (end < status_line_min || memcmp(bytes, version_prefix, version_length) != 0 || bytes[status_start - 1] != ' ') {
        return false;
    }
    uint32_t status = 0;
    for (uint32_t i = status_start; i < status_start + status_digits; i++) {
        uint32_t digit = bytes[i];
        if (bytes[i] < '0' || bytes[i] > '9') {
            return false;
        }
        status = status * decimal + digit - '0';
    }
    fields->status = status;
    return true;
}

static uint32_t head_end(const uint8_t *bytes, uint32_t available) {
    uint32_t limit = available < transport_head_bytes ? available : transport_head_bytes;
    for (uint32_t place = 0; place + terminator_bytes <= limit; place++) {
        if (memcmp(bytes + place, terminator, terminator_bytes) == 0) {
            return place + terminator_bytes;
        }
    }
    return 0;
}

static uint32_t apply_websocket(TransportLink *link, const HeadFields *fields) {
    if (fields->status != switching) {
        return transport_error_status;
    }
    if (!fields->accepted || !fields->upgrade) {
        return transport_error_handshake;
    }
    link->phase = phase_frames;
    return transport_error_none;
}

static void choose_body(TransportLink *link, const HeadFields *fields) {
    bool empty = fields->status == no_content || fields->status == not_modified;
    link->body = fields->chunked && !empty ? body_chunked : fields->has_length || empty ? body_length : body_close;
    link->left = empty || fields->chunked ? 0 : fields->length;
    link->chunk = chunk_size;
    link->phase = phase_body;
}

static uint32_t apply_head(TransportLink *link, const HeadFields *fields) {
    link->status = fields->status;
    if (fields->malformed) {
        return transport_error_head;
    }
    if (link->websocket) {
        return apply_websocket(link, fields);
    }
    if (fields->status < success_first || fields->status > success_last) {
        return transport_error_status;
    }
    choose_body(link, fields);
    return transport_error_none;
}

uint32_t http_head(TransportLink *link) {
    const uint8_t *bytes = link_cursor(link);
    uint32_t available = link_available(link);
    uint32_t end = head_end(bytes, available);
    if (end == 0) {
        return available >= transport_head_bytes ? transport_error_head : transport_error_none;
    }
    HeadFields fields;
    memset(&fields, 0, sizeof fields);
    if (!parse_status(bytes, end, &fields)) {
        return transport_error_head;
    }
    parse_fields(bytes, end, &fields, link->accept);
    link_consume(link, end);
    return apply_head(link, &fields);
}
