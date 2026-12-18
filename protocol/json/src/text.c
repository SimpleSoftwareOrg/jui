#include <stddef.h>
#include <string.h>

#include "protocol/json/src/internal.h"

enum {
    number_minus = 0,
    number_zero = 1,
    number_integer = 2,
    number_dot = 3,
    number_fraction = 4,
    number_mark = 5,
    number_sign = 6,
    number_exponent = 7,
    number_end = 8,
    number_bad = 9,
    number_states = 8,
    class_zero = 0,
    class_digit = 1,
    class_dot = 2,
    class_mark = 3,
    class_sign = 4,
    class_other = 5,
    class_count = 6
};

enum {
    control_limit = 0x20,
    ascii_limit = 0x80,
    hex_shift = 4,
    hex_digits = 4,
    hex_ten = 10,
    escape_count = 8,
    literal_count = 3,
    literal_room = 6,
    utf8_room = 4,
    utf8_shift = 6,
    utf8_low_bits = 0x3F,
    utf8_continuation = 0x80,
    utf8_continuation_last = 0xBF,
    utf8_two_first = 0xC2,
    utf8_two_last = 0xDF,
    utf8_three_first = 0xE0,
    utf8_three_last = 0xEF,
    utf8_four_first = 0xF0,
    utf8_four_last = 0xF4,
    utf8_e0_low = 0xA0,
    utf8_ed_lead = 0xED,
    utf8_ed_high = 0x9F,
    utf8_f0_low = 0x90,
    utf8_f4_high = 0x8F,
    surrogate_high_first = 0xD800,
    surrogate_high_last = 0xDBFF,
    surrogate_low_first = 0xDC00,
    surrogate_low_last = 0xDFFF,
    surrogate_shift = 10,
    supplementary_base = 0x10000
};

static const uint8_t number_moves[number_states][class_count] = {
    {number_zero, number_integer, number_bad, number_bad, number_bad, number_bad},
    {number_end, number_end, number_dot, number_mark, number_end, number_end},
    {number_integer, number_integer, number_dot, number_mark, number_end, number_end},
    {number_fraction, number_fraction, number_bad, number_bad, number_bad, number_bad},
    {number_fraction, number_fraction, number_end, number_mark, number_end, number_end},
    {number_exponent, number_exponent, number_bad, number_bad, number_sign, number_bad},
    {number_exponent, number_exponent, number_bad, number_bad, number_bad, number_bad},
    {number_exponent, number_exponent, number_end, number_end, number_end, number_end},
};

static const uint8_t escape_names[escape_count] = {'"', '\\', '/', 'b', 'f', 'n', 'r', 't'};
static const uint8_t escape_bytes[escape_count] = {'"', '\\', '/', '\b', '\f', '\n', '\r', '\t'};
static const uint8_t literal_texts[literal_count][literal_room] = {"true", "false", "null"};
static const uint32_t literal_lengths[literal_count] = {4, 5, 4};
static const uint32_t literal_events[literal_count] = {json_event_true, json_event_false, json_event_null};
static const uint32_t utf8_limits[utf8_room] = {0x80, 0x800, 0x10000, 0x110000};
static const uint32_t utf8_leads[utf8_room] = {0x00, 0xC0, 0xE0, 0xF0};

uint32_t json_append(JsonTokenizer *tokenizer, uint8_t byte) {
    if (tokenizer->text_length >= json_string_cap) {
        return json_error_string;
    }
    tokenizer->text[tokenizer->text_length] = byte;
    tokenizer->text_length++;
    return json_error_none;
}

uint32_t json_begin_string(JsonTokenizer *tokenizer, bool is_key) {
    tokenizer->mode = mode_string;
    tokenizer->string_is_key = is_key;
    tokenizer->text_length = 0;
    tokenizer->utf8_pending = 0;
    return json_error_none;
}

static uint32_t finish_string(JsonTokenizer *tokenizer, JsonEvent *event) {
    if (tokenizer->string_is_key) {
        tokenizer->mode = mode_colon;
        json_emit(event, json_event_key, tokenizer->text, tokenizer->text_length);
        return json_error_none;
    }
    json_value_finished(tokenizer);
    json_emit(event, json_event_string, tokenizer->text, tokenizer->text_length);
    return json_error_none;
}

static void expect_continuations(JsonTokenizer *tokenizer, uint32_t count, uint32_t low, uint32_t high) {
    tokenizer->utf8_pending = count;
    tokenizer->utf8_low = low;
    tokenizer->utf8_high = high;
}

typedef struct {
    uint32_t first;
    uint32_t last;
    uint32_t low_lead;
    uint32_t low;
    uint32_t high_lead;
    uint32_t high;
} Utf8Lead;

static const Utf8Lead lead_table[utf8_room - 1] = {
    {utf8_two_first, utf8_two_last, 0, utf8_continuation, 0, utf8_continuation_last},
    {utf8_three_first, utf8_three_last, utf8_three_first, utf8_e0_low, utf8_ed_lead, utf8_ed_high},
    {utf8_four_first, utf8_four_last, utf8_four_first, utf8_f0_low, utf8_four_last, utf8_f4_high},
};

static uint32_t start_utf8(JsonTokenizer *tokenizer, uint8_t byte) {
    for (uint32_t i = 0; i + 1 < utf8_room; i++) {
        const Utf8Lead *lead = &lead_table[i];
        if (byte >= lead->first && byte <= lead->last) {
            uint32_t low = byte == lead->low_lead ? lead->low : utf8_continuation;
            expect_continuations(tokenizer, i + 1, low, byte == lead->high_lead ? lead->high : utf8_continuation_last);
            return json_append(tokenizer, byte);
        }
    }
    return json_error_utf8;
}

static uint32_t continue_utf8(JsonTokenizer *tokenizer, uint8_t byte) {
    if (byte < tokenizer->utf8_low || byte > tokenizer->utf8_high) {
        return json_error_utf8;
    }
    tokenizer->utf8_low = utf8_continuation;
    tokenizer->utf8_high = utf8_continuation_last;
    tokenizer->utf8_pending--;
    return json_append(tokenizer, byte);
}

static uint32_t step_string(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    if (tokenizer->utf8_pending > 0) {
        return continue_utf8(tokenizer, byte);
    }
    if (byte == '"') {
        return finish_string(tokenizer, event);
    }
    if (byte == '\\') {
        tokenizer->mode = mode_escape;
        return json_error_none;
    }
    if (byte < control_limit) {
        return json_error_syntax;
    }
    if (byte >= ascii_limit) {
        return start_utf8(tokenizer, byte);
    }
    return json_append(tokenizer, byte);
}

static void begin_hex(JsonTokenizer *tokenizer) {
    tokenizer->mode = mode_unicode;
    tokenizer->hex_count = 0;
    tokenizer->hex_value = 0;
}

static uint32_t step_escape(JsonTokenizer *tokenizer, uint8_t byte) {
    if (byte == 'u') {
        begin_hex(tokenizer);
        return json_error_none;
    }
    for (uint32_t i = 0; i < escape_count; i++) {
        if (escape_names[i] == byte) {
            tokenizer->mode = mode_string;
            return json_append(tokenizer, escape_bytes[i]);
        }
    }
    return json_error_escape;
}

static uint32_t append_code_point(JsonTokenizer *tokenizer, uint32_t code_point) {
    uint8_t encoded[utf8_room];
    uint32_t count = 1;
    while (count < utf8_room && code_point >= utf8_limits[count - 1]) {
        count++;
    }
    uint32_t rest = code_point;
    for (uint32_t i = count - 1; i > 0; i--) {
        encoded[i] = (utf8_continuation | (rest & utf8_low_bits)) & UINT8_MAX;
        rest >>= utf8_shift;
    }
    encoded[0] = (utf8_leads[count - 1] | rest) & UINT8_MAX;
    uint32_t error = json_error_none;
    for (uint32_t i = 0; i < count && error == json_error_none; i++) {
        error = json_append(tokenizer, encoded[i]);
    }
    return error;
}

static uint32_t finish_low_surrogate(JsonTokenizer *tokenizer, uint32_t unit) {
    tokenizer->expecting_low = false;
    if (unit < surrogate_low_first || unit > surrogate_low_last) {
        return json_error_escape;
    }
    tokenizer->mode = mode_string;
    uint32_t high = (tokenizer->high_surrogate - surrogate_high_first) << surrogate_shift;
    return append_code_point(tokenizer, supplementary_base + high + (unit - surrogate_low_first));
}

static uint32_t finish_unicode(JsonTokenizer *tokenizer) {
    uint32_t unit = tokenizer->hex_value;
    if (tokenizer->expecting_low) {
        return finish_low_surrogate(tokenizer, unit);
    }
    if (unit >= surrogate_low_first && unit <= surrogate_low_last) {
        return json_error_escape;
    }
    if (unit >= surrogate_high_first && unit <= surrogate_high_last) {
        tokenizer->high_surrogate = unit;
        tokenizer->expecting_low = true;
        tokenizer->mode = mode_surrogate_backslash;
        return json_error_none;
    }
    tokenizer->mode = mode_string;
    return append_code_point(tokenizer, unit);
}

static bool hex_value(uint8_t byte, uint32_t *value) {
    if (json_is_digit(byte)) {
        *value = (uint32_t)byte - '0';
    } else if (byte >= 'a' && byte <= 'f') {
        *value = (uint32_t)byte - 'a' + hex_ten;
    } else if (byte >= 'A' && byte <= 'F') {
        *value = (uint32_t)byte - 'A' + hex_ten;
    } else {
        return false;
    }
    return true;
}

static uint32_t step_unicode(JsonTokenizer *tokenizer, uint8_t byte) {
    uint32_t digit = 0;
    if (!hex_value(byte, &digit)) {
        return json_error_escape;
    }
    tokenizer->hex_value = (tokenizer->hex_value << hex_shift) | digit;
    tokenizer->hex_count++;
    if (tokenizer->hex_count < hex_digits) {
        return json_error_none;
    }
    return finish_unicode(tokenizer);
}

static uint32_t step_surrogate(JsonTokenizer *tokenizer, uint8_t byte) {
    if (tokenizer->mode == mode_surrogate_backslash) {
        tokenizer->mode = mode_surrogate_u;
        return byte == '\\' ? json_error_none : json_error_escape;
    }
    if (byte != 'u') {
        return json_error_escape;
    }
    begin_hex(tokenizer);
    return json_error_none;
}

uint32_t json_begin_number(JsonTokenizer *tokenizer, uint8_t byte) {
    tokenizer->mode = mode_number;
    tokenizer->text_length = 0;
    tokenizer->number_state = byte == '-' ? number_minus : byte == '0' ? number_zero : number_integer;
    return json_append(tokenizer, byte);
}

static uint32_t number_class(uint8_t byte) {
    if (byte == '0') {
        return class_zero;
    }
    if (json_is_digit(byte)) {
        return class_digit;
    }
    if (byte == '.') {
        return class_dot;
    }
    if (byte == 'e' || byte == 'E') {
        return class_mark;
    }
    return byte == '+' || byte == '-' ? class_sign : class_other;
}

uint32_t json_finish_number(JsonTokenizer *tokenizer, JsonEvent *event) {
    uint32_t state = tokenizer->number_state;
    if (state != number_zero && state != number_integer && state != number_fraction && state != number_exponent) {
        return json_error_syntax;
    }
    json_value_finished(tokenizer);
    json_emit(event, json_event_number, tokenizer->text, tokenizer->text_length);
    return json_error_none;
}

static uint32_t step_number(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    uint32_t next = number_moves[tokenizer->number_state][number_class(byte)];
    if (next == number_bad) {
        return json_error_syntax;
    }
    if (next == number_end) {
        tokenizer->hold = true;
        return json_finish_number(tokenizer, event);
    }
    if (tokenizer->text_length >= json_number_cap) {
        return json_error_number;
    }
    tokenizer->number_state = next;
    return json_append(tokenizer, byte);
}

uint32_t json_begin_literal(JsonTokenizer *tokenizer, uint8_t byte) {
    for (uint32_t kind = 0; kind < literal_count; kind++) {
        if (literal_texts[kind][0] == byte) {
            tokenizer->mode = mode_literal;
            tokenizer->literal_kind = kind;
            tokenizer->literal_index = 1;
            return json_error_none;
        }
    }
    return json_error_syntax;
}

static uint32_t step_literal(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    uint32_t kind = tokenizer->literal_kind;
    if (literal_texts[kind][tokenizer->literal_index] != byte) {
        return json_error_syntax;
    }
    tokenizer->literal_index++;
    if (tokenizer->literal_index < literal_lengths[kind]) {
        return json_error_none;
    }
    json_value_finished(tokenizer);
    json_emit(event, literal_events[kind], NULL, 0);
    return json_error_none;
}

uint32_t json_step_text(JsonTokenizer *tokenizer, uint8_t byte, JsonEvent *event) {
    switch (tokenizer->mode) {
    case mode_string:
        return step_string(tokenizer, byte, event);
    case mode_escape:
        return step_escape(tokenizer, byte);
    case mode_unicode:
        return step_unicode(tokenizer, byte);
    case mode_number:
        return step_number(tokenizer, byte, event);
    case mode_literal:
        return step_literal(tokenizer, byte, event);
    default:
        return step_surrogate(tokenizer, byte);
    }
}

static bool is_plain(uint8_t byte) {
    return byte >= control_limit && byte < ascii_limit && byte != '"' && byte != '\\';
}

uint32_t json_plain_run(JsonTokenizer *tokenizer, const uint8_t *bytes, uint32_t length) {
    if (tokenizer->mode != mode_string || tokenizer->utf8_pending > 0) {
        return 0;
    }
    uint32_t room = json_string_cap - tokenizer->text_length;
    uint32_t limit = length < room ? length : room;
    uint32_t run = 0;
    while (run < limit && is_plain(bytes[run])) {
        run++;
    }
    memcpy(tokenizer->text + tokenizer->text_length, bytes, run);
    tokenizer->text_length += run;
    return run;
}
