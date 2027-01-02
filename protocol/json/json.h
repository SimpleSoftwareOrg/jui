#ifndef JUI_PROTOCOL_JSON_JSON_H
#define JUI_PROTOCOL_JSON_JSON_H

#include <stdbool.h>
#include <stdint.h>

enum {
    json_depth_cap = 128,
    json_string_cap = 8192,
    json_number_cap = 64,
    json_kind_words = 4
};

enum {
    json_event_none = 0,
    json_event_start = 1,
    json_event_object_begin = 2,
    json_event_object_end = 3,
    json_event_array_begin = 4,
    json_event_array_end = 5,
    json_event_key = 6,
    json_event_string = 7,
    json_event_number = 8,
    json_event_true = 9,
    json_event_false = 10,
    json_event_null = 11,
    json_event_end = 12,
    json_event_error = 13
};

enum {
    json_error_none = 0,
    json_error_syntax = 1,
    json_error_depth = 2,
    json_error_string = 3,
    json_error_number = 4,
    json_error_utf8 = 5,
    json_error_escape = 6,
    json_error_end = 7
};

typedef struct {
    uint32_t kind;
    uint32_t error;
    const uint8_t *text;
    uint32_t length;
} JsonEvent;

typedef struct {
    uint32_t mode;
    uint32_t number_state;
    uint32_t literal_kind;
    uint32_t literal_index;
    uint32_t utf8_pending;
    uint32_t utf8_low;
    uint32_t utf8_high;
    uint32_t hex_count;
    uint32_t hex_value;
    uint32_t high_surrogate;
    uint32_t depth;
    uint32_t text_length;
    bool string_is_key;
    bool expecting_low;
    bool hold;
    bool end_of_input;
    uint32_t kinds[json_kind_words];
    uint8_t text[json_string_cap];
} JsonTokenizer;

void json_open(JsonTokenizer *tokenizer);
__attribute__((warn_unused_result)) uint32_t json_next(JsonTokenizer *tokenizer, const uint8_t *bytes, uint32_t length, JsonEvent *event);
void json_end_of_input(JsonTokenizer *tokenizer);
__attribute__((warn_unused_result)) bool json_idle(const JsonTokenizer *tokenizer);

#endif
