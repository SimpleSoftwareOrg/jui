#ifndef JSON_COMPARE_H
#define JSON_COMPARE_H

#include <stddef.h>

struct json_span {
    const char *start;
    const char *end;
};

struct json_span json_span_of(const char *text);
const char *json_skip_value(const char *cursor, const char *end);
int json_equal(struct json_span left, struct json_span right);
int json_member(struct json_span object, const char *key, struct json_span *value);
int json_entry(struct json_span container, size_t index, struct json_span *key, struct json_span *value);
size_t json_string_text(struct json_span value, char *out, size_t capacity);
int json_item(struct json_span array, size_t index, struct json_span *value);
size_t json_count(struct json_span container);
int json_is_kind(struct json_span value, char kind);

#endif
