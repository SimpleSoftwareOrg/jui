#include <stddef.h>
#include <string.h>

#include "protocol/json/src/internal.h"

enum { bits_per_word = 32 };

_Static_assert(json_kind_words * bits_per_word == json_depth_cap, "one kind bit per level");

void json_open(JsonTokenizer *tokenizer) {
    memset(tokenizer, 0, offsetof(JsonTokenizer, text));
    tokenizer->mode = mode_between;
}

void json_end_of_input(JsonTokenizer *tokenizer) {
    tokenizer->end_of_input = true;
}

bool json_idle(const JsonTokenizer *tokenizer) {
    return tokenizer->mode == mode_between;
}

void json_emit(JsonEvent *event, uint32_t kind, const uint8_t *text, uint32_t length) {
    event->kind = kind;
    event->text = text;
    event->length = length;
}

bool json_is_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

static bool is_whitespace(uint8_t byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

static void reset_document(JsonTokenizer *tokenizer) {
    tokenizer->depth = 0;
    tokenizer->text_length = 0;
    tokenizer->utf8_pending = 0;
    tokenizer->expecting_low = false;
}

static bool top_is_object(const JsonTokenizer *tokenizer) {
    uint32_t level = tokenizer->depth - 1;
    return ((tokenizer->kinds[level / bits_per_word] >> (level % bits_per_word)) & 1) != 0;
}

static void set_top_kind(JsonTokenizer *tokenizer, bool is_object) {
    uint32_t level = tokenizer->depth - 1;
    uint32_t bit = (uint32_t)1 << (level % bits_per_word);
    if (is_object) {
        tokenizer->kinds[level / bits_per_word] |= bit;
    } else {
        tokenizer->kinds[level / bits_per_word] &= ~bit;
    }
}

void json_value_finished(JsonTokenizer *tokenizer) {
    tokenizer->mode = tokenizer->depth == 0 ? mode_end_pending : mode_after_value;
}

static uint32_t open_container(JsonTokenizer *tokenizer, bool is_object, JsonEvent *event) {
    if (tokenizer->depth >= json_depth_cap) {
        return json_error_depth;
    }
    tokenizer->depth++;
    set_top_kind(tokenizer, is_object);
    tokenizer->mode = is_object ? mode_first_key : mode_first_value;
    json_emit(event, is_object ? json_event_object_begin : json_event_array_begin, NULL, 0);
    return json_error_none;
}

static uint32_t close_container(JsonTokenizer *tokenizer, bool is_object, JsonEvent *event) {
    if (tokenizer->depth == 0 || top_is_object(tokenizer) != is_object) {
        return json_error_syntax;
    }
    tokenizer->depth--;
    json_value_finished(tokenizer);
    json_emit(event, is_object ? json_event_object_end : json_event_array_end, NULL, 0);
    return json_error_none;
}

static uint32_t begin_value(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    if (byte == '{' || byte == '[') {
        return open_container(tokenizer, byte == '{', event);
    }
    if (byte == '"') {
        return json_begin_string(tokenizer, false);
    }
    if (byte == '-' || json_is_digit(byte)) {
        return json_begin_number(tokenizer, byte);
    }
    return json_begin_literal(tokenizer, byte);
}

static uint32_t step_between(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    if (is_whitespace(byte)) {
        return json_error_none;
    }
    tokenizer->mode = mode_started;
    tokenizer->hold = true;
    json_emit(event, json_event_start, NULL, 0);
    return json_error_none;
}

static uint32_t step_started(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    reset_document(tokenizer);
    return begin_value(tokenizer, byte, event);
}

static uint32_t step_value(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    if (is_whitespace(byte)) {
        return json_error_none;
    }
    if (byte == ']' && tokenizer->mode == mode_first_value) {
        return close_container(tokenizer, false, event);
    }
    return begin_value(tokenizer, byte, event);
}

static uint32_t step_key(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    if (is_whitespace(byte)) {
        return json_error_none;
    }
    if (byte == '"') {
        return json_begin_string(tokenizer, true);
    }
    if (byte == '}' && tokenizer->mode == mode_first_key) {
        return close_container(tokenizer, true, event);
    }
    return json_error_syntax;
}

static uint32_t step_colon(JsonTokenizer *tokenizer, uint8_t byte) {
    if (is_whitespace(byte)) {
        return json_error_none;
    }
    if (byte != ':') {
        return json_error_syntax;
    }
    tokenizer->mode = mode_value;
    return json_error_none;
}

static uint32_t step_after_value(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    if (is_whitespace(byte)) {
        return json_error_none;
    }
    if (byte == ',') {
        tokenizer->mode = top_is_object(tokenizer) ? mode_key : mode_value;
        return json_error_none;
    }
    if (byte == '}' || byte == ']') {
        return close_container(tokenizer, byte == '}', event);
    }
    return json_error_syntax;
}

static uint32_t step_skip_line(JsonTokenizer *tokenizer, uint8_t byte) {
    if (byte == '\n') {
        tokenizer->mode = mode_between;
    }
    return json_error_none;
}

static uint32_t step_structure(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    switch (tokenizer->mode) {
    case mode_between:
        return step_between(tokenizer, byte, event);
    case mode_started:
        return step_started(tokenizer, byte, event);
    case mode_value:
    case mode_first_value:
        return step_value(tokenizer, byte, event);
    case mode_first_key:
    case mode_key:
        return step_key(tokenizer, byte, event);
    case mode_colon:
        return step_colon(tokenizer, byte);
    case mode_after_value:
        return step_after_value(tokenizer, byte, event);
    default:
        return step_skip_line(tokenizer, byte);
    }
}

static uint32_t step(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    if (tokenizer->mode >= mode_string && tokenizer->mode <= mode_literal) {
        return json_step_text(tokenizer, byte, event);
    }
    return step_structure(tokenizer, byte, event);
}

static void fail(JsonTokenizer *tokenizer, uint32_t error, bool at_newline, JsonEvent *event) {
    reset_document(tokenizer);
    tokenizer->mode = at_newline ? mode_between : mode_skip_line;
    tokenizer->hold = false;
    json_emit(event, json_event_error, NULL, 0);
    event->error = error;
}

static uint32_t step_byte(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    tokenizer->hold = false;
    uint32_t error = step(tokenizer, byte, event);
    if (error != json_error_none) {
        fail(tokenizer, error, byte == '\n', event);
    }
    return tokenizer->hold ? 0 : 1;
}

static bool pending_end(JsonTokenizer *tokenizer, JsonEvent *event) {
    if (tokenizer->mode != mode_end_pending) {
        return false;
    }
    tokenizer->mode = mode_between;
    json_emit(event, json_event_end, NULL, 0);
    return true;
}

static void finish_input(JsonTokenizer *tokenizer, JsonEvent *event) {
    uint32_t error = json_error_none;
    if (tokenizer->mode == mode_number && tokenizer->depth == 0) {
        error = json_finish_number(tokenizer, event);
    } else if (tokenizer->mode == mode_between || tokenizer->mode == mode_skip_line) {
        tokenizer->mode = mode_between;
        tokenizer->end_of_input = false;
    } else {
        error = json_error_end;
    }
    if (error != json_error_none) {
        fail(tokenizer, error, true, event);
    }
}

uint32_t json_next(JsonTokenizer *tokenizer, const uint8_t *bytes, uint32_t length, JsonEvent *event) {
    json_emit(event, json_event_none, NULL, 0);
    event->error = json_error_none;
    if (pending_end(tokenizer, event)) {
        return 0;
    }
    if (length == 0 && tokenizer->end_of_input) {
        finish_input(tokenizer, event);
    }
    uint32_t index = 0;
    while (index < length && event->kind == json_event_none) {
        index += json_plain_run(tokenizer, bytes + index, length - index);
        if (index < length) {
            index += step_byte(tokenizer, bytes[index], event);
        }
    }
    return index;
}
