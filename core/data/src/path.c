#include "path.h"
#include "tree.h"

#include <string.h>

enum {
    digit_zero = '0'
};

static const char forbidden_proto[] = "__proto__";
static const char forbidden_constructor[] = "constructor";
static const char forbidden_prototype[] = "prototype";

bool path_next_raw(const uint8_t *bytes, uint32_t length, uint32_t *offset, JuiBytes *segment) {
    uint32_t start = *offset;
    while (start < length && bytes[start] == '/') {
        start++;
    }
    if (start >= length) {
        *offset = start;
        return false;
    }
    uint32_t end = start;
    while (end < length && bytes[end] != '/') {
        end++;
    }
    segment->bytes = bytes + start;
    segment->length = end - start;
    *offset = end;
    return true;
}

static uint8_t unescaped(JuiBytes segment, uint32_t *offset) {
    uint8_t byte = segment.bytes[*offset];
    *offset += 1;
    if (byte != '~' || *offset >= segment.length) {
        return byte;
    }
    uint8_t code = segment.bytes[*offset];
    if (code == '0' || code == '1') {
        *offset += 1;
        return code == '0' ? '~' : '/';
    }
    return byte;
}

bool path_decode(JuiBytes segment, uint8_t *out, uint32_t capacity, uint32_t *length) {
    uint32_t offset = 0;
    uint32_t written = 0;
    while (offset < segment.length) {
        if (written >= capacity) {
            return false;
        }
        out[written] = unescaped(segment, &offset);
        written++;
    }
    *length = written;
    return true;
}

bool path_is_key_raw(const uint8_t *seg_bytes, uint32_t seg_length, const uint8_t *key_bytes, uint32_t key_length) {
    JuiBytes segment = {seg_bytes, seg_length};
    uint32_t offset = 0;
    uint32_t position = 0;
    while (offset < seg_length && position < key_length) {
        if (unescaped(segment, &offset) != key_bytes[position]) {
            return false;
        }
        position++;
    }
    return offset == seg_length && position == key_length;
}

bool path_index_below_raw(const uint8_t *bytes, uint32_t length, uint32_t *index, uint32_t limit) {
    if (length == 0 || (bytes[0] == '0' && length > 1)) {
        return false;
    }
    uint32_t value = 0;
    for (uint32_t i = 0; i < length; i++) {
        uint8_t byte = bytes[i];
        if (byte < '0' || byte > '9' || value > limit) {
            return false;
        }
        uint32_t digit = byte;
        value = value * jui_number_base + digit - digit_zero;
    }
    *index = value;
    return value <= limit;
}

bool path_index_raw(const uint8_t *bytes, uint32_t length, uint32_t *index) {
    return path_index_below_raw(bytes, length, index, jui_data_index_limit);
}

static bool equals_word(const uint8_t *bytes, uint32_t seg_length, const char *word, uint32_t length) {
    return seg_length == length && memcmp(bytes, word, length) == 0;
}

bool path_forbidden_raw(const uint8_t *bytes, uint32_t length) {
    return equals_word(bytes, length, forbidden_proto, sizeof forbidden_proto - 1) ||
           equals_word(bytes, length, forbidden_constructor, sizeof forbidden_constructor - 1) ||
           equals_word(bytes, length, forbidden_prototype, sizeof forbidden_prototype - 1);
}

bool jui_data_paths_related_raw(const uint8_t *left_bytes, uint32_t left_length, const uint8_t *right_bytes, uint32_t right_length) {
    uint32_t left_offset = 0;
    uint32_t right_offset = 0;
    JuiBytes left_segment = {0, 0};
    JuiBytes right_segment = {0, 0};
    while (path_next_raw(left_bytes, left_length, &left_offset, &left_segment) &&
           path_next_raw(right_bytes, right_length, &right_offset, &right_segment)) {
        if (!tree_bytes_equal(left_segment, right_segment)) {
            return false;
        }
    }
    return true;
}
