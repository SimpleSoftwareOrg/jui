#ifndef JSON_TOKENIZER_H
#define JSON_TOKENIZER_H

#include <stddef.h>
#include <stdint.h>

#include "jui_codes.h"
#include "jui_limits.h"

enum json_event {
    JSON_OBJECT_BEGIN,
    JSON_OBJECT_END,
    JSON_ARRAY_BEGIN,
    JSON_ARRAY_END,
    JSON_KEY,
    JSON_STRING,
    JSON_NUMBER,
    JSON_TRUE,
    JSON_FALSE,
    JSON_NULL,
    JSON_DOCUMENT_END
};

struct json_sink {
    enum jui_code (*on_event)(void *context, enum json_event event, const char *text, uint32_t length);
    void (*on_failure)(void *context, enum jui_code code);
    void *context;
};

struct json_tokenizer {
    struct json_sink sink;
    uint8_t mode;
    uint8_t string_is_key;
    uint8_t number_state;
    uint8_t literal_kind;
    uint8_t literal_index;
    uint8_t utf8_pending;
    uint8_t utf8_low;
    uint8_t utf8_high;
    uint8_t hex_count;
    uint8_t expecting_low_surrogate;
    uint8_t muted;
    enum jui_code first_failure;
    uint16_t depth;
    uint32_t hex_value;
    uint32_t high_surrogate;
    uint32_t text_length;
    uint64_t consumed;
    uint8_t container_is_object[JUI_JSON_DEPTH_CAP / 8];
    char text[JUI_STRING_CAP];
};

void json_tokenizer_init(struct json_tokenizer *tokenizer, struct json_sink sink);
enum jui_code json_tokenizer_feed(struct json_tokenizer *tokenizer, const char *bytes, size_t length);
enum jui_code json_tokenizer_finish(struct json_tokenizer *tokenizer);

#endif
