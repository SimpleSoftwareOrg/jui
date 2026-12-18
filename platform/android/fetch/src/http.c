#include <string.h>

#include "platform/android/fetch/fetch.h"

enum http_constants {
    decimal_base = 10,
    number_digits = 10,
    status_digits = 3,
    version_bytes = 8,
    line_break_bytes = 2,
    headers_end_bytes = 4,
    case_bit = 0x20
};

struct http_slice {
    const uint8_t *bytes;
    uint32_t length;
};

static const char *const method_names[] = {"GET ", "POST "};

static bool append(struct fetch_buffer *out, const uint8_t *bytes, uint32_t length) {
    if (out->capacity - out->used < length) {
        return false;
    }
    if (length > 0) {
        memcpy(out->bytes + out->used, bytes, length);
    }
    out->used += length;
    return true;
}

static bool append_text(struct fetch_buffer *out, const char *text) {
    return append(out, (const uint8_t *)text, (uint32_t)strlen(text));
}

static bool append_number(struct fetch_buffer *out, uint32_t value) {
    uint8_t digits[number_digits];
    uint32_t count = 0;
    do {
        digits[number_digits - 1 - count] = (uint8_t)((uint8_t)'0' + value % decimal_base);
        value /= decimal_base;
        count++;
    } while (value > 0 && count < number_digits);
    return append(out, digits + number_digits - count, count);
}

static bool safe_text(const char *text) {
    return text != NULL && text[0] != 0 && strpbrk(text, " \t\r\n") == NULL;
}

static bool append_body(struct fetch_buffer *out, const struct fetch_request *request) {
    if (request->method != fetch_post) {
        return append_text(out, "\r\n");
    }
    bool typed = request->content_type == NULL || (append_text(out, "Content-Type: ") && append_text(out, request->content_type) &&
                                                   append_text(out, "\r\n"));
    return typed && append_text(out, "Content-Length: ") && append_number(out, request->body_length) && append_text(out, "\r\n\r\n") &&
           append(out, request->body, request->body_length);
}

bool fetch_format(const struct fetch_request *request, struct fetch_buffer *out) {
    out->used = 0;
    if (request->method > fetch_post || !safe_text(request->host) || !safe_text(request->path)) {
        return false;
    }
    if (request->content_type != NULL && strpbrk(request->content_type, "\r\n") != NULL) {
        return false;
    }
    bool head = append_text(out, method_names[request->method]) && append_text(out, request->path) && append_text(out, " HTTP/1.1\r\nHost: ") &&
                append_text(out, request->host) && append_text(out, "\r\nConnection: close\r\n");
    return head && append_body(out, request);
}

static uint32_t find_text(struct http_slice slice, uint32_t from, const char *text) {
    uint32_t size = (uint32_t)strlen(text);
    for (uint32_t index = from; size <= slice.length && index <= slice.length - size; index++) {
        if (memcmp(slice.bytes + index, text, size) == 0) {
            return index;
        }
    }
    return slice.length;
}

static uint8_t lower(uint8_t byte) {
    return byte >= (uint8_t)'A' && byte <= (uint8_t)'Z' ? (uint8_t)(byte | case_bit) : byte;
}

static bool same_word(struct http_slice slice, const char *word) {
    size_t size = strlen(word);
    if (slice.length != size) {
        return false;
    }
    for (uint32_t index = 0; index < slice.length; index++) {
        if (lower(slice.bytes[index]) != (uint8_t)word[index]) {
            return false;
        }
    }
    return true;
}

static bool holds_word(struct http_slice slice, const char *word) {
    uint32_t size = (uint32_t)strlen(word);
    for (uint32_t index = 0; size <= slice.length && index <= slice.length - size; index++) {
        struct http_slice part = {slice.bytes + index, size};
        if (same_word(part, word)) {
            return true;
        }
    }
    return false;
}

static bool is_digit(uint8_t byte) {
    return byte >= (uint8_t)'0' && byte <= (uint8_t)'9';
}

static bool is_blank(uint8_t byte) {
    return byte == (uint8_t)' ' || byte == (uint8_t)'\t';
}

static struct http_slice trim(struct http_slice slice) {
    while (slice.length > 0 && is_blank(slice.bytes[0])) {
        slice.bytes++;
        slice.length--;
    }
    while (slice.length > 0 && is_blank(slice.bytes[slice.length - 1])) {
        slice.length--;
    }
    return slice;
}

static bool read_number(struct http_slice slice, uint32_t *value) {
    uint64_t total = 0;
    for (uint32_t index = 0; index < slice.length; index++) {
        if (!is_digit(slice.bytes[index])) {
            return false;
        }
        total = total * decimal_base + (uint64_t)(slice.bytes[index] - (uint8_t)'0');
        if (total > UINT32_MAX) {
            return false;
        }
    }
    *value = (uint32_t)total;
    return slice.length > 0;
}

static uint32_t read_status(struct http_slice line, struct fetch_response *response) {
    struct http_slice code = {line.bytes + version_bytes + 1, status_digits};
    bool versioned = line.length >= version_bytes + 1 + status_digits && memcmp(line.bytes, "HTTP/1.", version_bytes - 1) == 0;
    if (!versioned || !is_digit(line.bytes[version_bytes - 1]) || line.bytes[version_bytes] != (uint8_t)' ') {
        return fetch_malformed;
    }
    if (line.length > version_bytes + 1 + status_digits && line.bytes[version_bytes + 1 + status_digits] != (uint8_t)' ') {
        return fetch_malformed;
    }
    return read_number(code, &response->status) ? fetch_complete : fetch_malformed;
}

static uint32_t read_length(struct http_slice value, struct fetch_response *response) {
    uint32_t length = 0;
    if (!read_number(value, &length) || (response->sized && response->body_length != length)) {
        return fetch_malformed;
    }
    response->sized = true;
    response->body_length = length;
    return fetch_complete;
}

static uint32_t read_header(struct http_slice line, struct fetch_response *response) {
    struct http_slice whole = line;
    uint32_t colon = find_text(whole, 0, ":");
    if (colon == 0 || colon == line.length) {
        return fetch_malformed;
    }
    struct http_slice name = {line.bytes, colon};
    struct http_slice value = trim((struct http_slice){line.bytes + colon + 1, line.length - colon - 1});
    if (same_word(name, "content-length")) {
        return read_length(value, response);
    }
    if (same_word(name, "transfer-encoding")) {
        return holds_word(value, "chunked") ? fetch_chunked : fetch_malformed;
    }
    return fetch_complete;
}

static uint32_t read_headers(struct http_slice head, struct fetch_response *response) {
    uint32_t start = 0;
    uint32_t verdict = fetch_complete;
    while (verdict == fetch_complete && start < head.length) {
        uint32_t end = find_text(head, start, "\r\n");
        struct http_slice line = {head.bytes + start, end - start};
        verdict = start == 0 ? read_status(line, response) : read_header(line, response);
        start = end + line_break_bytes;
    }
    return verdict;
}

uint32_t fetch_parse(const uint8_t *bytes, uint32_t length, struct fetch_response *response) {
    struct http_slice whole = {bytes, length};
    *response = (struct fetch_response){0};
    uint32_t end = find_text(whole, 0, "\r\n\r\n");
    if (end == length) {
        return fetch_truncated;
    }
    struct http_slice head = {bytes, end};
    uint32_t verdict = read_headers(head, response);
    if (verdict != fetch_complete) {
        return verdict;
    }
    response->body_offset = end + headers_end_bytes;
    uint32_t available = length - response->body_offset;
    if (response->sized && response->body_length > available) {
        return fetch_truncated;
    }
    response->body_length = response->sized ? response->body_length : available;
    return fetch_complete;
}
