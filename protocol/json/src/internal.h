#ifndef JUI_PROTOCOL_JSON_SRC_INTERNAL_H
#define JUI_PROTOCOL_JSON_SRC_INTERNAL_H

#include "protocol/json/json.h"

enum {
    mode_between = 0,
    mode_started = 1,
    mode_value = 2,
    mode_first_key = 3,
    mode_key = 4,
    mode_colon = 5,
    mode_first_value = 6,
    mode_after_value = 7,
    mode_string = 8,
    mode_escape = 9,
    mode_unicode = 10,
    mode_surrogate_backslash = 11,
    mode_surrogate_u = 12,
    mode_number = 13,
    mode_literal = 14,
    mode_skip_line = 15,
    mode_end_pending = 16
};

static inline void json_emit(JsonEvent *event, uint32_t kind, const uint8_t *text, uint32_t length) {
    event->kind = kind;
    event->text = text;
    event->length = length;
}

static inline void json_value_finished(JsonTokenizer *tokenizer) {
    tokenizer->mode = tokenizer->depth == 0 ? mode_end_pending : mode_after_value;
}

__attribute__((warn_unused_result)) static inline bool json_is_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

__attribute__((warn_unused_result)) static inline uint32_t json_begin_string(JsonTokenizer *tokenizer, bool is_key) {
    tokenizer->mode = mode_string;
    tokenizer->string_is_key = is_key;
    tokenizer->text_length = 0;
    tokenizer->utf8_pending = 0;
    return json_error_none;
}

__attribute__((warn_unused_result)) uint32_t json_append(JsonTokenizer *tokenizer, uint8_t byte);
__attribute__((warn_unused_result)) uint32_t json_begin_number(JsonTokenizer *tokenizer, uint8_t byte);
__attribute__((warn_unused_result)) uint32_t json_begin_literal(JsonTokenizer *tokenizer, uint8_t byte);
__attribute__((warn_unused_result)) uint32_t json_finish_number(JsonTokenizer *tokenizer, JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t json_step_text(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event);
__attribute__((warn_unused_result)) uint32_t json_plain_run(JsonTokenizer *tokenizer, const uint8_t *bytes, uint32_t length);

#endif
