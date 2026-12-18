#include "json_tokenizer.h"

#include <string.h>

enum tokenizer_mode {
    MODE_BETWEEN,
    MODE_VALUE,
    MODE_FIRST_KEY,
    MODE_KEY,
    MODE_COLON,
    MODE_FIRST_VALUE,
    MODE_AFTER_VALUE,
    MODE_STRING,
    MODE_ESCAPE,
    MODE_UNICODE,
    MODE_SURROGATE_BACKSLASH,
    MODE_SURROGATE_U,
    MODE_NUMBER,
    MODE_LITERAL,
    MODE_SKIP_LINE
};

enum number_state {
    NUMBER_MINUS,
    NUMBER_ZERO,
    NUMBER_INTEGER,
    NUMBER_DOT,
    NUMBER_FRACTION,
    NUMBER_EXPONENT_MARK,
    NUMBER_EXPONENT_SIGN,
    NUMBER_EXPONENT
};

enum step_result {
    STEP_CONSUMED,
    STEP_REPEAT
};

static const char *const literal_texts[3] = {"true", "false", "null"};
static const uint8_t literal_lengths[3] = {4, 5, 4};
static const enum json_event literal_events[3] = {JSON_TRUE, JSON_FALSE, JSON_NULL};

void json_tokenizer_init(struct json_tokenizer *tokenizer, struct json_sink sink)
{
    memset(tokenizer, 0, offsetof(struct json_tokenizer, text));
    tokenizer->sink = sink;
    tokenizer->mode = MODE_BETWEEN;
}

static int is_whitespace(uint8_t byte)
{
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

static int is_digit(uint8_t byte)
{
    return byte >= '0' && byte <= '9';
}

static void reset_document(struct json_tokenizer *tokenizer)
{
    tokenizer->muted = 0;
    tokenizer->depth = 0;
    tokenizer->text_length = 0;
    tokenizer->utf8_pending = 0;
    tokenizer->expecting_low_surrogate = 0;
}

static void report(struct json_tokenizer *tokenizer, enum jui_code code)
{
    if (tokenizer->first_failure == JUI_OK) {
        tokenizer->first_failure = code;
    }
    tokenizer->sink.on_failure(tokenizer->sink.context, code);
}

static void fail(struct json_tokenizer *tokenizer, enum jui_code code, uint8_t byte)
{
    if (!tokenizer->muted) {
        report(tokenizer, code);
    }
    reset_document(tokenizer);
    tokenizer->mode = byte == '\n' ? MODE_BETWEEN : MODE_SKIP_LINE;
}

static enum jui_code emit(struct json_tokenizer *tokenizer, enum json_event event, const char *text, uint32_t length)
{
    if (!tokenizer->muted) {
        enum jui_code code = tokenizer->sink.on_event(tokenizer->sink.context, event, text, length);
        if (code != JUI_OK) {
            tokenizer->muted = 1;
            report(tokenizer, code);
        }
    }
    if (event == JSON_DOCUMENT_END) {
        tokenizer->muted = 0;
    }
    return JUI_OK;
}

static int top_is_object(const struct json_tokenizer *tokenizer)
{
    uint16_t level = (uint16_t)(tokenizer->depth - 1);
    return (tokenizer->container_is_object[level / 8] >> (level % 8)) & 1;
}

static void set_top_kind(struct json_tokenizer *tokenizer, int is_object)
{
    uint16_t level = (uint16_t)(tokenizer->depth - 1);
    uint8_t bit = (uint8_t)(1u << (level % 8));
    if (is_object) {
        tokenizer->container_is_object[level / 8] |= bit;
    } else {
        tokenizer->container_is_object[level / 8] &= (uint8_t)~bit;
    }
}

static enum jui_code value_finished(struct json_tokenizer *tokenizer)
{
    if (tokenizer->depth == 0) {
        tokenizer->mode = MODE_BETWEEN;
        return emit(tokenizer, JSON_DOCUMENT_END, NULL, 0);
    }
    tokenizer->mode = MODE_AFTER_VALUE;
    return JUI_OK;
}

static enum jui_code append_text(struct json_tokenizer *tokenizer, const char *bytes, uint32_t length)
{
    if (length > JUI_STRING_CAP - tokenizer->text_length) {
        return JUI_VALIDATION_FAILED;
    }
    memcpy(tokenizer->text + tokenizer->text_length, bytes, length);
    tokenizer->text_length += length;
    return JUI_OK;
}

static enum jui_code append_code_point(struct json_tokenizer *tokenizer, uint32_t code_point)
{
    char encoded[4];
    uint32_t length;
    if (code_point < 0x80) {
        encoded[0] = (char)code_point;
        length = 1;
    } else if (code_point < 0x800) {
        encoded[0] = (char)(0xC0 | (code_point >> 6));
        encoded[1] = (char)(0x80 | (code_point & 0x3F));
        length = 2;
    } else if (code_point < 0x10000) {
        encoded[0] = (char)(0xE0 | (code_point >> 12));
        encoded[1] = (char)(0x80 | ((code_point >> 6) & 0x3F));
        encoded[2] = (char)(0x80 | (code_point & 0x3F));
        length = 3;
    } else {
        encoded[0] = (char)(0xF0 | (code_point >> 18));
        encoded[1] = (char)(0x80 | ((code_point >> 12) & 0x3F));
        encoded[2] = (char)(0x80 | ((code_point >> 6) & 0x3F));
        encoded[3] = (char)(0x80 | (code_point & 0x3F));
        length = 4;
    }
    return append_text(tokenizer, encoded, length);
}

static enum jui_code open_container(struct json_tokenizer *tokenizer, int is_object)
{
    if (tokenizer->depth >= JUI_JSON_DEPTH_CAP) {
        return JUI_RECURSION_LIMIT_EXCEEDED;
    }
    tokenizer->depth++;
    set_top_kind(tokenizer, is_object);
    tokenizer->mode = is_object ? MODE_FIRST_KEY : MODE_FIRST_VALUE;
    return emit(tokenizer, is_object ? JSON_OBJECT_BEGIN : JSON_ARRAY_BEGIN, NULL, 0);
}

static enum jui_code close_container(struct json_tokenizer *tokenizer, int is_object)
{
    enum jui_code code;
    if (tokenizer->depth == 0 || top_is_object(tokenizer) != is_object) {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->depth--;
    code = emit(tokenizer, is_object ? JSON_OBJECT_END : JSON_ARRAY_END, NULL, 0);
    if (code != JUI_OK) {
        return code;
    }
    return value_finished(tokenizer);
}

static void begin_string(struct json_tokenizer *tokenizer, int is_key)
{
    tokenizer->mode = MODE_STRING;
    tokenizer->string_is_key = (uint8_t)is_key;
    tokenizer->text_length = 0;
    tokenizer->utf8_pending = 0;
}

static enum jui_code begin_number(struct json_tokenizer *tokenizer, uint8_t byte)
{
    tokenizer->mode = MODE_NUMBER;
    tokenizer->text_length = 0;
    tokenizer->number_state = byte == '-' ? NUMBER_MINUS : byte == '0' ? NUMBER_ZERO : NUMBER_INTEGER;
    return append_text(tokenizer, (const char *)&byte, 1);
}

static enum jui_code begin_literal(struct json_tokenizer *tokenizer, uint8_t kind)
{
    tokenizer->mode = MODE_LITERAL;
    tokenizer->literal_kind = kind;
    tokenizer->literal_index = 1;
    return JUI_OK;
}

static enum jui_code begin_value(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (byte == '{') {
        return open_container(tokenizer, 1);
    }
    if (byte == '[') {
        return open_container(tokenizer, 0);
    }
    if (byte == '"') {
        begin_string(tokenizer, 0);
        return JUI_OK;
    }
    if (byte == '-' || is_digit(byte)) {
        return begin_number(tokenizer, byte);
    }
    if (byte == 't') {
        return begin_literal(tokenizer, 0);
    }
    if (byte == 'f') {
        return begin_literal(tokenizer, 1);
    }
    if (byte == 'n') {
        return begin_literal(tokenizer, 2);
    }
    return JUI_VALIDATION_FAILED;
}

static enum jui_code step_between(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (is_whitespace(byte)) {
        return JUI_OK;
    }
    reset_document(tokenizer);
    return begin_value(tokenizer, byte);
}

static enum jui_code step_value(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (is_whitespace(byte)) {
        return JUI_OK;
    }
    return begin_value(tokenizer, byte);
}

static enum jui_code step_first_value(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (byte == ']') {
        return close_container(tokenizer, 0);
    }
    return step_value(tokenizer, byte);
}

static enum jui_code step_key(struct json_tokenizer *tokenizer, uint8_t byte, int may_close)
{
    if (is_whitespace(byte)) {
        return JUI_OK;
    }
    if (byte == '"') {
        begin_string(tokenizer, 1);
        return JUI_OK;
    }
    if (byte == '}' && may_close) {
        return close_container(tokenizer, 1);
    }
    return JUI_VALIDATION_FAILED;
}

static enum jui_code step_colon(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (is_whitespace(byte)) {
        return JUI_OK;
    }
    if (byte != ':') {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->mode = MODE_VALUE;
    return JUI_OK;
}

static enum jui_code step_after_value(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (is_whitespace(byte)) {
        return JUI_OK;
    }
    if (byte == ',') {
        tokenizer->mode = top_is_object(tokenizer) ? MODE_KEY : MODE_VALUE;
        return JUI_OK;
    }
    if (byte == '}') {
        return close_container(tokenizer, 1);
    }
    if (byte == ']') {
        return close_container(tokenizer, 0);
    }
    return JUI_VALIDATION_FAILED;
}

static enum jui_code finish_string(struct json_tokenizer *tokenizer)
{
    enum jui_code code;
    if (tokenizer->string_is_key) {
        tokenizer->mode = MODE_COLON;
        return emit(tokenizer, JSON_KEY, tokenizer->text, tokenizer->text_length);
    }
    code = emit(tokenizer, JSON_STRING, tokenizer->text, tokenizer->text_length);
    if (code != JUI_OK) {
        return code;
    }
    return value_finished(tokenizer);
}

static enum jui_code start_utf8_sequence(struct json_tokenizer *tokenizer, uint8_t byte)
{
    tokenizer->utf8_low = 0x80;
    tokenizer->utf8_high = 0xBF;
    if (byte >= 0xC2 && byte <= 0xDF) {
        tokenizer->utf8_pending = 1;
    } else if (byte >= 0xE0 && byte <= 0xEF) {
        tokenizer->utf8_pending = 2;
        tokenizer->utf8_low = byte == 0xE0 ? 0xA0 : 0x80;
        tokenizer->utf8_high = byte == 0xED ? 0x9F : 0xBF;
    } else if (byte >= 0xF0 && byte <= 0xF4) {
        tokenizer->utf8_pending = 3;
        tokenizer->utf8_low = byte == 0xF0 ? 0x90 : 0x80;
        tokenizer->utf8_high = byte == 0xF4 ? 0x8F : 0xBF;
    } else {
        return JUI_VALIDATION_FAILED;
    }
    return append_text(tokenizer, (const char *)&byte, 1);
}

static enum jui_code continue_utf8_sequence(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (byte < tokenizer->utf8_low || byte > tokenizer->utf8_high) {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->utf8_low = 0x80;
    tokenizer->utf8_high = 0xBF;
    tokenizer->utf8_pending--;
    return append_text(tokenizer, (const char *)&byte, 1);
}

static enum jui_code step_string(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (tokenizer->utf8_pending > 0) {
        return continue_utf8_sequence(tokenizer, byte);
    }
    if (byte == '"') {
        return finish_string(tokenizer);
    }
    if (byte == '\\') {
        tokenizer->mode = MODE_ESCAPE;
        return JUI_OK;
    }
    if (byte < 0x20) {
        return JUI_VALIDATION_FAILED;
    }
    if (byte >= 0x80) {
        return start_utf8_sequence(tokenizer, byte);
    }
    return append_text(tokenizer, (const char *)&byte, 1);
}

static char escaped_byte(uint8_t byte)
{
    switch (byte) {
    case '"':
        return '"';
    case '\\':
        return '\\';
    case '/':
        return '/';
    case 'b':
        return '\b';
    case 'f':
        return '\f';
    case 'n':
        return '\n';
    case 'r':
        return '\r';
    case 't':
        return '\t';
    default:
        return 0;
    }
}

static enum jui_code step_escape(struct json_tokenizer *tokenizer, uint8_t byte)
{
    char decoded = escaped_byte(byte);
    if (byte == 'u') {
        tokenizer->mode = MODE_UNICODE;
        tokenizer->hex_count = 0;
        tokenizer->hex_value = 0;
        return JUI_OK;
    }
    if (decoded == 0) {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->mode = MODE_STRING;
    return append_text(tokenizer, &decoded, 1);
}

static int hex_digit_value(uint8_t byte)
{
    if (is_digit(byte)) {
        return byte - '0';
    }
    if (byte >= 'a' && byte <= 'f') {
        return byte - 'a' + 10;
    }
    if (byte >= 'A' && byte <= 'F') {
        return byte - 'A' + 10;
    }
    return -1;
}

static enum jui_code finish_unicode_escape(struct json_tokenizer *tokenizer)
{
    uint32_t unit = tokenizer->hex_value;
    if (tokenizer->expecting_low_surrogate) {
        tokenizer->expecting_low_surrogate = 0;
        if (unit < 0xDC00 || unit > 0xDFFF) {
            return JUI_VALIDATION_FAILED;
        }
        tokenizer->mode = MODE_STRING;
        return append_code_point(tokenizer, 0x10000 + ((tokenizer->high_surrogate - 0xD800) << 10) + (unit - 0xDC00));
    }
    if (unit >= 0xDC00 && unit <= 0xDFFF) {
        return JUI_VALIDATION_FAILED;
    }
    if (unit >= 0xD800 && unit <= 0xDBFF) {
        tokenizer->high_surrogate = unit;
        tokenizer->expecting_low_surrogate = 1;
        tokenizer->mode = MODE_SURROGATE_BACKSLASH;
        return JUI_OK;
    }
    tokenizer->mode = MODE_STRING;
    return append_code_point(tokenizer, unit);
}

static enum jui_code step_unicode(struct json_tokenizer *tokenizer, uint8_t byte)
{
    int digit = hex_digit_value(byte);
    if (digit < 0) {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->hex_value = (tokenizer->hex_value << 4) | (uint32_t)digit;
    tokenizer->hex_count++;
    if (tokenizer->hex_count < 4) {
        return JUI_OK;
    }
    return finish_unicode_escape(tokenizer);
}

static enum jui_code step_surrogate_backslash(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (byte != '\\') {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->mode = MODE_SURROGATE_U;
    return JUI_OK;
}

static enum jui_code step_surrogate_u(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (byte != 'u') {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->mode = MODE_UNICODE;
    tokenizer->hex_count = 0;
    tokenizer->hex_value = 0;
    return JUI_OK;
}

static int number_is_complete(uint8_t state)
{
    return state == NUMBER_ZERO || state == NUMBER_INTEGER || state == NUMBER_FRACTION || state == NUMBER_EXPONENT;
}

static int next_number_state(uint8_t state, uint8_t byte)
{
    int digit = is_digit(byte);
    switch (state) {
    case NUMBER_MINUS:
        return byte == '0' ? NUMBER_ZERO : digit ? NUMBER_INTEGER : -1;
    case NUMBER_ZERO:
        return byte == '.' ? NUMBER_DOT : (byte == 'e' || byte == 'E') ? NUMBER_EXPONENT_MARK : -1;
    case NUMBER_INTEGER:
        return digit ? NUMBER_INTEGER : byte == '.' ? NUMBER_DOT : (byte == 'e' || byte == 'E') ? NUMBER_EXPONENT_MARK : -1;
    case NUMBER_DOT:
        return digit ? NUMBER_FRACTION : -2;
    case NUMBER_FRACTION:
        return digit ? NUMBER_FRACTION : (byte == 'e' || byte == 'E') ? NUMBER_EXPONENT_MARK : -1;
    case NUMBER_EXPONENT_MARK:
        return (byte == '+' || byte == '-') ? NUMBER_EXPONENT_SIGN : digit ? NUMBER_EXPONENT : -2;
    case NUMBER_EXPONENT_SIGN:
        return digit ? NUMBER_EXPONENT : -2;
    case NUMBER_EXPONENT:
        return digit ? NUMBER_EXPONENT : -1;
    default:
        return -2;
    }
}

static enum jui_code finish_number(struct json_tokenizer *tokenizer)
{
    enum jui_code code;
    if (!number_is_complete(tokenizer->number_state)) {
        return JUI_VALIDATION_FAILED;
    }
    code = emit(tokenizer, JSON_NUMBER, tokenizer->text, tokenizer->text_length);
    if (code != JUI_OK) {
        return code;
    }
    return value_finished(tokenizer);
}

static enum jui_code step_number(struct json_tokenizer *tokenizer, uint8_t byte, int *repeat)
{
    int next = next_number_state(tokenizer->number_state, byte);
    if (next >= 0) {
        if (tokenizer->text_length >= JUI_NUMBER_CAP) {
            return JUI_VALIDATION_FAILED;
        }
        tokenizer->number_state = (uint8_t)next;
        tokenizer->text[tokenizer->text_length++] = (char)byte;
        return JUI_OK;
    }
    if (next == -2) {
        return JUI_VALIDATION_FAILED;
    }
    *repeat = 1;
    return finish_number(tokenizer);
}

static enum jui_code step_literal(struct json_tokenizer *tokenizer, uint8_t byte)
{
    uint8_t kind = tokenizer->literal_kind;
    if ((uint8_t)literal_texts[kind][tokenizer->literal_index] != byte) {
        return JUI_VALIDATION_FAILED;
    }
    tokenizer->literal_index++;
    if (tokenizer->literal_index < literal_lengths[kind]) {
        return JUI_OK;
    }
    {
        enum jui_code code = emit(tokenizer, literal_events[kind], NULL, 0);
        if (code != JUI_OK) {
            return code;
        }
    }
    return value_finished(tokenizer);
}

static enum jui_code step_skip_line(struct json_tokenizer *tokenizer, uint8_t byte)
{
    if (byte == '\n') {
        tokenizer->mode = MODE_BETWEEN;
    }
    return JUI_OK;
}

static enum jui_code step_structure(struct json_tokenizer *tokenizer, uint8_t byte)
{
    switch (tokenizer->mode) {
    case MODE_BETWEEN:
        return step_between(tokenizer, byte);
    case MODE_VALUE:
        return step_value(tokenizer, byte);
    case MODE_FIRST_VALUE:
        return step_first_value(tokenizer, byte);
    case MODE_FIRST_KEY:
        return step_key(tokenizer, byte, 1);
    case MODE_KEY:
        return step_key(tokenizer, byte, 0);
    case MODE_COLON:
        return step_colon(tokenizer, byte);
    case MODE_AFTER_VALUE:
        return step_after_value(tokenizer, byte);
    default:
        return step_skip_line(tokenizer, byte);
    }
}

static enum jui_code step(struct json_tokenizer *tokenizer, uint8_t byte, int *repeat)
{
    switch (tokenizer->mode) {
    case MODE_STRING:
        return step_string(tokenizer, byte);
    case MODE_ESCAPE:
        return step_escape(tokenizer, byte);
    case MODE_UNICODE:
        return step_unicode(tokenizer, byte);
    case MODE_SURROGATE_BACKSLASH:
        return step_surrogate_backslash(tokenizer, byte);
    case MODE_SURROGATE_U:
        return step_surrogate_u(tokenizer, byte);
    case MODE_NUMBER:
        return step_number(tokenizer, byte, repeat);
    case MODE_LITERAL:
        return step_literal(tokenizer, byte);
    default:
        return step_structure(tokenizer, byte);
    }
}

static int is_plain_string_byte(uint8_t byte)
{
    return byte >= 0x20 && byte < 0x80 && byte != '"' && byte != '\\';
}

static size_t plain_run_length(const uint8_t *bytes, size_t length)
{
    size_t index = 0;
    while (index < length && is_plain_string_byte(bytes[index])) {
        index++;
    }
    return index;
}

static size_t copy_plain_run(struct json_tokenizer *tokenizer, const uint8_t *bytes, size_t length)
{
    size_t run = plain_run_length(bytes, length);
    size_t room = JUI_STRING_CAP - tokenizer->text_length;
    if (run > room) {
        run = room;
    }
    memcpy(tokenizer->text + tokenizer->text_length, bytes, run);
    tokenizer->text_length += (uint32_t)run;
    return run;
}

enum jui_code json_tokenizer_feed(struct json_tokenizer *tokenizer, const char *bytes, size_t length)
{
    const uint8_t *input = (const uint8_t *)bytes;
    size_t index = 0;
    tokenizer->first_failure = JUI_OK;
    while (index < length) {
        int repeat = 0;
        enum jui_code code;
        if (tokenizer->mode == MODE_STRING && tokenizer->utf8_pending == 0) {
            size_t run = copy_plain_run(tokenizer, input + index, length - index);
            index += run;
            if (index == length) {
                break;
            }
        }
        code = step(tokenizer, input[index], &repeat);
        if (code != JUI_OK) {
            fail(tokenizer, code, input[index]);
            repeat = 0;
        }
        if (!repeat) {
            index++;
        }
    }
    tokenizer->consumed += length;
    return tokenizer->first_failure;
}

enum jui_code json_tokenizer_finish(struct json_tokenizer *tokenizer)
{
    enum jui_code code = JUI_OK;
    tokenizer->first_failure = JUI_OK;
    if (tokenizer->mode == MODE_NUMBER && tokenizer->depth == 0) {
        code = finish_number(tokenizer);
    } else if (tokenizer->mode != MODE_BETWEEN && tokenizer->mode != MODE_SKIP_LINE) {
        code = JUI_VALIDATION_FAILED;
    }
    if (code != JUI_OK) {
        fail(tokenizer, code, '\n');
    }
    tokenizer->mode = MODE_BETWEEN;
    reset_document(tokenizer);
    return tokenizer->first_failure;
}
