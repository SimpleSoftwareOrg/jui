#include <stdlib.h>
#include <string.h>

#include "json_compare.h"

#define JSON_TEXT_CAP 16384
#define JSON_NUMBER_CAP 64

static const char *skip_space(const char *cursor, const char *end)
{
    while (cursor < end && (*cursor == ' ' || *cursor == '\t' || *cursor == '\n' || *cursor == '\r')) {
        cursor++;
    }
    return cursor;
}

struct json_span json_span_of(const char *text)
{
    struct json_span span;
    span.start = text;
    span.end = text + strlen(text);
    span.start = skip_space(span.start, span.end);
    return span;
}

static const char *skip_string(const char *cursor, const char *end)
{
    cursor++;
    while (cursor < end && *cursor != '"') {
        cursor += *cursor == '\\' ? 2 : 1;
    }
    return cursor < end ? cursor + 1 : NULL;
}

static const char *skip_container(const char *cursor, const char *end)
{
    char close = *cursor == '{' ? '}' : ']';
    cursor = skip_space(cursor + 1, end);
    while (cursor != NULL && cursor < end && *cursor != close) {
        cursor = json_skip_value(cursor, end);
        cursor = cursor != NULL ? skip_space(cursor, end) : NULL;
        if (cursor != NULL && cursor < end && (*cursor == ',' || *cursor == ':')) {
            cursor = skip_space(cursor + 1, end);
        }
    }
    return cursor != NULL && cursor < end ? cursor + 1 : NULL;
}

const char *json_skip_value(const char *cursor, const char *end)
{
    cursor = skip_space(cursor, end);
    if (cursor >= end) {
        return NULL;
    }
    if (*cursor == '"') {
        return skip_string(cursor, end);
    }
    if (*cursor == '{' || *cursor == '[') {
        return skip_container(cursor, end);
    }
    while (cursor < end && strchr(",:]} \t\r\n", *cursor) == NULL) {
        cursor++;
    }
    return cursor;
}

static void append_utf8(char *out, size_t *length, unsigned long code_point)
{
    if (*length + 4 >= JSON_TEXT_CAP) {
        return;
    }
    if (code_point < 0x80) {
        out[(*length)++] = (char)code_point;
    } else if (code_point < 0x800) {
        out[(*length)++] = (char)(0xC0 | (code_point >> 6));
        out[(*length)++] = (char)(0x80 | (code_point & 0x3F));
    } else if (code_point < 0x10000) {
        out[(*length)++] = (char)(0xE0 | (code_point >> 12));
        out[(*length)++] = (char)(0x80 | ((code_point >> 6) & 0x3F));
        out[(*length)++] = (char)(0x80 | (code_point & 0x3F));
    } else {
        out[(*length)++] = (char)(0xF0 | (code_point >> 18));
        out[(*length)++] = (char)(0x80 | ((code_point >> 12) & 0x3F));
        out[(*length)++] = (char)(0x80 | ((code_point >> 6) & 0x3F));
        out[(*length)++] = (char)(0x80 | (code_point & 0x3F));
    }
}

static unsigned long read_hex(const char *cursor)
{
    char digits[5];
    memcpy(digits, cursor, 4);
    digits[4] = '\0';
    return strtoul(digits, NULL, 16);
}

static const char *decode_escape(const char *cursor, const char *end, char *out, size_t *length)
{
    static const char plain_from[] = "\"\\/bfnrt";
    static const char plain_to[] = "\"\\/\b\f\n\r\t";
    unsigned long code_point;
    const char *found = strchr(plain_from, cursor[1]);
    if (cursor[1] != 'u' && found != NULL) {
        append_utf8(out, length, (unsigned char)plain_to[found - plain_from]);
        return cursor + 2;
    }
    if (cursor + 6 > end) {
        return end;
    }
    code_point = read_hex(cursor + 2);
    cursor += 6;
    if (code_point >= 0xD800 && code_point < 0xDC00 && cursor + 6 <= end && cursor[0] == '\\' && cursor[1] == 'u') {
        code_point = 0x10000 + ((code_point - 0xD800) << 10) + (read_hex(cursor + 2) - 0xDC00);
        cursor += 6;
    }
    append_utf8(out, length, code_point);
    return cursor;
}

static size_t decode_string(struct json_span value, char *out)
{
    const char *cursor = value.start + 1;
    const char *end = value.end - 1;
    size_t length = 0;
    while (cursor < end) {
        if (*cursor == '\\') {
            cursor = decode_escape(cursor, end, out, &length);
        } else if (length + 1 < JSON_TEXT_CAP) {
            out[length++] = *cursor++;
        } else {
            cursor++;
        }
    }
    return length;
}

static int strings_equal(struct json_span left, struct json_span right)
{
    static char left_text[JSON_TEXT_CAP];
    static char right_text[JSON_TEXT_CAP];
    size_t left_length = decode_string(left, left_text);
    size_t right_length = decode_string(right, right_text);
    return left_length == right_length && memcmp(left_text, right_text, left_length) == 0;
}

static double number_of(struct json_span value)
{
    char digits[JSON_NUMBER_CAP];
    size_t length = (size_t)(value.end - value.start);
    if (length >= JSON_NUMBER_CAP) {
        length = JSON_NUMBER_CAP - 1;
    }
    memcpy(digits, value.start, length);
    digits[length] = '\0';
    return strtod(digits, NULL);
}

static int next_entry(struct json_span container, const char **cursor, struct json_span *key, struct json_span *value)
{
    const char *position = skip_space(*cursor, container.end);
    if (position >= container.end || *position == '}' || *position == ']') {
        return 0;
    }
    if (*position == ',') {
        position = skip_space(position + 1, container.end);
    }
    if (*container.start == '{') {
        key->start = position;
        key->end = json_skip_value(position, container.end);
        position = skip_space(key->end, container.end) + 1;
    }
    value->start = skip_space(position, container.end);
    value->end = json_skip_value(value->start, container.end);
    *cursor = value->end;
    return value->end != NULL;
}

size_t json_count(struct json_span container)
{
    const char *cursor = container.start + 1;
    struct json_span key;
    struct json_span value;
    size_t count = 0;
    while (next_entry(container, &cursor, &key, &value)) {
        count++;
    }
    return count;
}

static int find_member(struct json_span object, struct json_span wanted_key, struct json_span *value)
{
    const char *cursor = object.start + 1;
    struct json_span key;
    while (next_entry(object, &cursor, &key, value)) {
        if (strings_equal(key, wanted_key)) {
            return 1;
        }
    }
    return 0;
}

static int objects_equal(struct json_span left, struct json_span right)
{
    const char *cursor = left.start + 1;
    struct json_span key;
    struct json_span value;
    struct json_span other;
    if (json_count(left) != json_count(right)) {
        return 0;
    }
    while (next_entry(left, &cursor, &key, &value)) {
        if (!find_member(right, key, &other) || !json_equal(value, other)) {
            return 0;
        }
    }
    return 1;
}

static int arrays_equal(struct json_span left, struct json_span right)
{
    const char *left_cursor = left.start + 1;
    const char *right_cursor = right.start + 1;
    struct json_span key;
    struct json_span left_value;
    struct json_span right_value;
    if (json_count(left) != json_count(right)) {
        return 0;
    }
    while (next_entry(left, &left_cursor, &key, &left_value)) {
        if (!next_entry(right, &right_cursor, &key, &right_value) || !json_equal(left_value, right_value)) {
            return 0;
        }
    }
    return 1;
}

int json_is_kind(struct json_span value, char kind)
{
    return value.start < value.end && *value.start == kind;
}

int json_equal(struct json_span left, struct json_span right)
{
    left.start = skip_space(left.start, left.end);
    right.start = skip_space(right.start, right.end);
    left.end = json_skip_value(left.start, left.end);
    right.end = json_skip_value(right.start, right.end);
    if (left.end == NULL || right.end == NULL || *left.start != *right.start) {
        if (left.end != NULL && right.end != NULL && strchr("-0123456789", *left.start) != NULL &&
            strchr("-0123456789", *right.start) != NULL) {
            return number_of(left) == number_of(right);
        }
        return 0;
    }
    switch (*left.start) {
    case '{':
        return objects_equal(left, right);
    case '[':
        return arrays_equal(left, right);
    case '"':
        return strings_equal(left, right);
    case 't':
    case 'f':
    case 'n':
        return left.end - left.start == right.end - right.start && memcmp(left.start, right.start, (size_t)(left.end - left.start)) == 0;
    default:
        return number_of(left) == number_of(right);
    }
}

int json_member(struct json_span object, const char *key, struct json_span *value)
{
    char quoted[JSON_TEXT_CAP];
    struct json_span wanted;
    size_t length = strlen(key);
    if (!json_is_kind(object, '{') || length + 3 > JSON_TEXT_CAP) {
        return 0;
    }
    quoted[0] = '"';
    memcpy(quoted + 1, key, length);
    quoted[length + 1] = '"';
    quoted[length + 2] = '\0';
    wanted.start = quoted;
    wanted.end = quoted + length + 2;
    return find_member(object, wanted, value);
}

int json_entry(struct json_span container, size_t index, struct json_span *key, struct json_span *value)
{
    const char *cursor = container.start + 1;
    size_t position = 0;
    while (next_entry(container, &cursor, key, value)) {
        if (position++ == index) {
            return 1;
        }
    }
    return 0;
}

size_t json_string_text(struct json_span value, char *out, size_t capacity)
{
    static char text[JSON_TEXT_CAP];
    size_t length = decode_string(value, text);
    if (length >= capacity) {
        length = capacity - 1;
    }
    memcpy(out, text, length);
    out[length] = '\0';
    return length;
}

int json_item(struct json_span array, size_t index, struct json_span *value)
{
    const char *cursor = array.start + 1;
    struct json_span key;
    size_t position = 0;
    if (!json_is_kind(array, '[')) {
        return 0;
    }
    while (next_entry(array, &cursor, &key, value)) {
        if (position++ == index) {
            return 1;
        }
    }
    return 0;
}
