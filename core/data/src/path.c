#include "path.h"
#include "tree.h"

#include <string.h>

enum {
    digit_zero = '0'
};

static const char forbidden_proto[] = "__proto__";
static const char forbidden_constructor[] = "constructor";
static const char forbidden_prototype[] = "prototype";

bool path_next(JuiBytes path, uint32_t *offset, JuiBytes *segment) {
    uint32_t start = *offset;
    while (start < path.length && path.bytes[start] == '/') {
        start++;
    }
    if (start >= path.length) {
        *offset = start;
        return false;
    }
    uint32_t end = start;
    while (end < path.length && path.bytes[end] != '/') {
        end++;
    }
    segment->bytes = path.bytes + start;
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

bool path_is_key(JuiBytes segment, JuiBytes key) {
    uint32_t offset = 0;
    uint32_t position = 0;
    while (offset < segment.length && position < key.length) {
        if (unescaped(segment, &offset) != key.bytes[position]) {
            return false;
        }
        position++;
    }
    return offset == segment.length && position == key.length;
}

bool path_index_below(JuiBytes segment, uint32_t *index, uint32_t limit) {
    if (segment.length == 0 || (segment.bytes[0] == '0' && segment.length > 1)) {
        return false;
    }
    uint32_t value = 0;
    for (uint32_t i = 0; i < segment.length; i++) {
        uint8_t byte = segment.bytes[i];
        if (byte < '0' || byte > '9' || value > limit) {
            return false;
        }
        uint32_t digit = byte;
        value = value * jui_number_base + digit - digit_zero;
    }
    *index = value;
    return value <= limit;
}

bool path_index(JuiBytes segment, uint32_t *index) {
    return path_index_below(segment, index, jui_data_index_limit);
}

static bool equals_word(JuiBytes segment, const char *word, uint32_t length) {
    return segment.length == length && memcmp(segment.bytes, word, length) == 0;
}

bool path_forbidden(JuiBytes segment) {
    return equals_word(segment, forbidden_proto, sizeof forbidden_proto - 1) ||
           equals_word(segment, forbidden_constructor, sizeof forbidden_constructor - 1) ||
           equals_word(segment, forbidden_prototype, sizeof forbidden_prototype - 1);
}

bool jui_data_paths_related(JuiBytes left, JuiBytes right) {
    uint32_t left_offset = 0;
    uint32_t right_offset = 0;
    JuiBytes left_segment = {0, 0};
    JuiBytes right_segment = {0, 0};
    bool left_more = path_next(left, &left_offset, &left_segment);
    bool right_more = path_next(right, &right_offset, &right_segment);
    while (left_more && right_more) {
        if (!tree_bytes_equal(left_segment, right_segment)) {
            return false;
        }
        left_more = path_next(left, &left_offset, &left_segment);
        right_more = path_next(right, &right_offset, &right_segment);
    }
    return true;
}
