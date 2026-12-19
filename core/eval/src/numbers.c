#include "internal.h"

enum {
    decimal_base = 10,
    exponent_cap = 1000,
    reader_shift_cap = 4096
};

static const int64_t mantissa_limit = 99999999999999999;

typedef struct {
    JuiBytes text;
    uint32_t spot;
    uint32_t end;
    int64_t mantissa;
    int32_t shift;
    uint32_t digits;
} Reader;

static bool blank_byte(uint8_t byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == '\v' || byte == '\f';
}

static bool digit_byte(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

static bool next_is(const Reader *reader, uint8_t byte) {
    return reader->spot < reader->end && reader->text.bytes[reader->spot] == byte;
}

static bool take(Reader *reader, uint8_t byte) {
    bool found = next_is(reader, byte);
    reader->spot += found ? 1 : 0;
    return found;
}

static bool read_sign(Reader *reader) {
    bool negative = next_is(reader, '-');
    reader->spot += negative || next_is(reader, '+') ? 1 : 0;
    return negative;
}

static void read_digits(Reader *reader, bool fraction) {
    while (reader->spot < reader->end && digit_byte(reader->text.bytes[reader->spot])) {
        int64_t digit = reader->text.bytes[reader->spot] - '0';
        if (reader->mantissa <= mantissa_limit / decimal_base) {
            reader->mantissa = reader->mantissa * decimal_base + digit;
            reader->shift -= fraction ? 1 : 0;
        } else {
            reader->shift += fraction ? 0 : 1;
        }
        reader->digits++;
        reader->spot++;
    }
}

static bool read_exponent(Reader *reader) {
    if (!take(reader, 'e') && !take(reader, 'E')) {
        return true;
    }
    bool negative = read_sign(reader);
    int32_t exponent = 0;
    uint32_t start = reader->spot;
    while (reader->spot < reader->end && digit_byte(reader->text.bytes[reader->spot])) {
        int32_t digit = reader->text.bytes[reader->spot] - '0';
        exponent = exponent < exponent_cap ? exponent * decimal_base + digit : exponent;
        reader->spot++;
    }
    reader->shift += negative ? -exponent : exponent;
    return reader->spot > start;
}

static bool scaled_up(int64_t *mantissa, int32_t shift) {
    for (int32_t i = 0; i < shift && i < reader_shift_cap; i++) {
        if (*mantissa > INT64_MAX / decimal_base) {
            return false;
        }
        *mantissa *= decimal_base;
    }
    return shift < reader_shift_cap;
}

static bool normalized(Reader *reader, bool negative, JuiNumber *number) {
    int64_t mantissa = negative ? -reader->mantissa : reader->mantissa;
    uint32_t scale = 0;
    if (reader->shift > 0) {
        number->mantissa = mantissa;
        number->scale = 0;
        return mantissa == 0 || scaled_up(&number->mantissa, reader->shift);
    }
    for (int32_t i = 0; i < -reader->shift && i < reader_shift_cap; i++) {
        bool past = scale >= jui_data_scale_cap;
        mantissa = past ? mantissa / decimal_base : mantissa;
        scale += past ? 0 : 1;
    }
    number->mantissa = mantissa;
    number->scale = scale;
    return true;
}

bool eval_parse_number(JuiBytes text, JuiNumber *number) {
    Reader reader = {text, 0, text.length, 0, 0, 0};
    while (reader.spot < reader.end && blank_byte(text.bytes[reader.spot])) {
        reader.spot++;
    }
    while (reader.end > reader.spot && blank_byte(text.bytes[reader.end - 1])) {
        reader.end--;
    }
    bool negative = read_sign(&reader);
    read_digits(&reader, false);
    if (take(&reader, '.')) {
        read_digits(&reader, true);
    }
    bool shaped = reader.digits > 0 && read_exponent(&reader) && reader.spot == reader.end;
    return shaped && normalized(&reader, negative, number);
}

bool eval_number(JuiValue value, JuiNumber *number) {
    number->mantissa = 0;
    number->scale = 0;
    if (value.type == jui_type_number) {
        *number = value.number;
        return value.number.scale <= jui_data_scale_cap;
    }
    if (value.type == jui_type_bool) {
        number->mantissa = value.flag ? 1 : 0;
        return true;
    }
    return value.type == jui_type_string && eval_parse_number(value.text, number);
}

static bool bound_holds(JuiValue bound, double number, bool lower) {
    JuiNumber limit = {0, 0};
    if (eval_missing(bound)) {
        return true;
    }
    if (!eval_number(bound, &limit)) {
        return false;
    }
    double edge = jui_number_to_double(limit);
    return lower ? number >= edge : number <= edge;
}

bool eval_bounds_hold(const EvalCall *call, double number) {
    static const char *const names[] = {"min", "max"};
    bool valid = true;
    for (uint32_t i = 0; valid && i < sizeof names / sizeof names[0]; i++) {
        valid = bound_holds(eval_argument(call, names[i]), number, i == 0);
    }
    return valid;
}

bool eval_decimals(const EvalCall *call, uint32_t fallback, uint32_t *decimals) {
    JuiValue given = eval_argument(call, "decimals");
    JuiValue whole = eval_blank(jui_type_number);
    *decimals = fallback;
    if (eval_missing(given)) {
        return true;
    }
    if (!eval_number(given, &whole.number)) {
        return false;
    }
    int32_t count = jui_expr_integer(whole);
    *decimals = 0;
    for (int32_t i = 0; i < count && *decimals <= jui_data_scale_cap; i++) {
        *decimals += 1;
    }
    return true;
}

bool eval_grouping(const EvalCall *call) {
    JuiValue grouping = eval_argument(call, "grouping");
    return eval_missing(grouping) || jui_eval_boolean(call->expr, call->data, grouping);
}

bool eval_amount(const EvalCall *call, JuiNumber *number) {
    JuiValue value = eval_argument(call, "value");
    if (value.type == jui_type_absent) {
        number->mantissa = 0;
        number->scale = 0;
        return true;
    }
    return eval_number(value, number);
}
