#include <string.h>

#include "ctest/ctest.h"
#include "core/expr/expr.h"

static JuiData data;
static JuiExpr expr;
static uint8_t code[4096];
static uint32_t code_length;

static void put(const void *bytes, uint32_t length) {
    memcpy(code + code_length, bytes, length);
    code_length += length;
}

static void emit(uint8_t value) {
    put(&value, 1);
}

static void word(uint32_t value) {
    put(&value, 4);
}

static void string_op(const char *text) {
    emit(jui_op_string);
    word((uint32_t)strlen(text));
    put(text, (uint32_t)strlen(text));
}

static void path_op(const char *text) {
    emit(jui_op_path);
    word((uint32_t)strlen(text));
    put(text, (uint32_t)strlen(text));
}

static void number_op(int64_t mantissa, uint8_t scale) {
    emit(jui_op_number);
    put(&mantissa, 8);
    emit(scale);
}

static void call_op(uint8_t function, uint8_t count) {
    emit(jui_op_call);
    emit(function);
    emit(count);
}

static JuiExprStatus run(JuiValue *value) {
    JuiExprInput input = {{code, code_length}, &data, jui_data_root(&data, 0)};
    code_length = 0;
    return jui_expr_eval(&expr, input, value);
}

static int text_is(JuiValue value, const char *expected) {
    JuiBytes text = {0, 0};
    if (jui_expr_text(&expr, value, &text) != jui_expr_ok) {
        return 0;
    }
    return text.length == strlen(expected) && memcmp(text.bytes, expected, text.length) == 0;
}

static void setup(void) {
    static uint8_t model[128];
    uint32_t length = 0;
    uint32_t count = 1;
    uint32_t name_length = 4;
    uint32_t value_length = 3;
    jui_data_init(&data);
    jui_data_open(&data, 0);
    model[length++] = 'o';
    memcpy(model + length, &count, 4);
    length += 4;
    model[length++] = 'k';
    memcpy(model + length, &name_length, 4);
    length += 4;
    memcpy(model + length, "name", 4);
    length += 4;
    model[length++] = 's';
    memcpy(model + length, &value_length, 4);
    length += 4;
    memcpy(model + length, "Ann", 3);
    length += 3;
    JuiBytes path = {(const uint8_t *)"/user", 5};
    JuiBytes value = {model, length};
    jui_data_set(&data, 0, path, value);
    code_length = 0;
}

typedef struct {
    int64_t mantissa;
    uint8_t scale;
} Decimal;

static int format_is(Decimal number, int32_t decimals, int grouping, const char *expected) {
    JuiValue value;
    call_op(jui_function_format_number, 3);
    number_op(number.mantissa, number.scale);
    if (decimals < 0) {
        emit(jui_op_absent);
    } else {
        number_op(decimals, 0);
    }
    emit(grouping < 0 ? jui_op_absent : grouping ? jui_op_true : jui_op_false);
    return run(&value) == jui_expr_ok && text_is(value, expected);
}

static void literals_and_paths(ctest_t *test) {
    setup();
    JuiValue value;
    string_op("hello");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "hello"));
    path_op("/user/name");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Ann"));
    path_op("user/name");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Ann"));
}

static void missing_and_container_paths(ctest_t *test) {
    setup();
    JuiValue value;
    path_op("/user/none");
    CHECK(test, run(&value) == jui_expr_ok && value.type == jui_type_absent);
    path_op("/user");
    CHECK(test, run(&value) == jui_expr_ok && value.type == jui_type_node);
}

static void format_number_cases(ctest_t *test) {
    setup();
    CHECK(test, format_is((Decimal){1234567, 3}, 2, 1, "1,234.57"));
    CHECK(test, format_is((Decimal){1234567, 3}, 0, 0, "1235"));
    CHECK(test, format_is((Decimal){12345, 1}, -1, -1, "1,234.5"));
    CHECK(test, format_is((Decimal){-1234567891, 3}, 1, 1, "-1,234,567.9"));
}

static void format_number_small_cases(ctest_t *test) {
    setup();
    CHECK(test, format_is((Decimal){5, 2}, 2, 1, "0.05"));
    CHECK(test, format_is((Decimal){-4, 1}, 0, 1, "0"));
    CHECK(test, format_is((Decimal){25, 1}, 0, 1, "3"));
    CHECK(test, format_is((Decimal){-25, 1}, 0, 1, "-3"));
    CHECK(test, format_is((Decimal){1000, 0}, 2, 1, "1,000.00"));
    CHECK(test, format_is((Decimal){123456789, 9}, -1, 1, "0.123"));
    CHECK(test, format_is((Decimal){INT64_MIN, 0}, 0, 0, "-9223372036854775808"));
}

static void format_number_rejects_text(ctest_t *test) {
    setup();
    JuiValue value;
    call_op(jui_function_format_number, 3);
    string_op("not_a_number");
    emit(jui_op_absent);
    emit(jui_op_absent);
    CHECK_EQ_U64(test, run(&value), jui_expr_type_error);
}

static void required_cases(ctest_t *test) {
    setup();
    JuiValue value;
    call_op(jui_function_required, 1);
    string_op("");
    CHECK(test, run(&value) == jui_expr_ok && !jui_expr_truthy(value));
    call_op(jui_function_required, 1);
    path_op("/user/name");
    CHECK(test, run(&value) == jui_expr_ok && jui_expr_truthy(value));
    call_op(jui_function_required, 1);
    path_op("/missing");
    CHECK(test, run(&value) == jui_expr_ok && !jui_expr_truthy(value));
    call_op(jui_function_required, 1);
    emit(jui_op_null);
    CHECK(test, run(&value) == jui_expr_ok && !jui_expr_truthy(value));
}

static void validation_result_turns_grouping_off(ctest_t *test) {
    setup();
    JuiValue value;
    call_op(jui_function_format_number, 3);
    number_op(1234, 0);
    number_op(0, 0);
    call_op(jui_function_required, 1);
    string_op("");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "1234"));
}

static void format_string_template(ctest_t *test) {
    setup();
    JuiValue value;
    call_op(jui_function_format_string, 1);
    emit(jui_op_concat);
    emit(5);
    string_op("Count: ");
    call_op(jui_function_format_number, 3);
    number_op(42, 0);
    emit(jui_op_absent);
    emit(jui_op_false);
    string_op(" (");
    emit(jui_op_true);
    string_op(")");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Count: 42 (true)"));
    emit(jui_op_concat);
    emit(3);
    string_op("Hi ");
    path_op("/user/name");
    number_op(25, 1);
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Hi Ann2.5"));
}

static void depth_limit(ctest_t *test) {
    setup();
    JuiValue value;
    for (uint32_t i = 0; i < jui_expr_depth_cap; i++) {
        call_op(jui_function_format_string, 1);
    }
    string_op("deep");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "deep"));
    for (uint32_t i = 0; i <= jui_expr_depth_cap; i++) {
        call_op(jui_function_format_string, 1);
    }
    string_op("deeper");
    CHECK_EQ_U64(test, run(&value), jui_expr_recursion_limit);
}

static void malformed_code(ctest_t *test) {
    setup();
    JuiValue value;
    emit(jui_op_string);
    word(99);
    CHECK_EQ_U64(test, run(&value), jui_expr_invalid);
    string_op("a");
    string_op("b");
    CHECK_EQ_U64(test, run(&value), jui_expr_invalid);
    call_op(jui_function_required, 1);
    CHECK_EQ_U64(test, run(&value), jui_expr_invalid);
    call_op(77, 1);
    emit(jui_op_null);
    CHECK_EQ_U64(test, run(&value), jui_expr_invalid);
    emit(200);
    CHECK_EQ_U64(test, run(&value), jui_expr_invalid);
    CHECK_EQ_U64(test, run(&value), jui_expr_invalid);
}

static void integers_round_half_away(ctest_t *test) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = jui_type_number;
    value.number.mantissa = 25;
    value.number.scale = 1;
    CHECK_EQ_U64(test, jui_expr_integer(value), 3);
    value.number.mantissa = -25;
    CHECK(test, jui_expr_integer(value) == -3);
    value.number.mantissa = 149;
    value.number.scale = 2;
    CHECK_EQ_U64(test, jui_expr_integer(value), 1);
    value.number.mantissa = INT64_MAX;
    value.number.scale = 0;
    CHECK_EQ_U64(test, jui_expr_integer(value), INT32_MAX);
}

static void paths_are_listed(ctest_t *test) {
    call_op(jui_function_format_string, 1);
    emit(jui_op_concat);
    emit(3);
    number_op(7, 0);
    path_op("/a");
    string_op("x");
    path_op("b/c");
    JuiBytes all = {code, code_length};
    uint32_t offset = 0;
    JuiBytes path = {0, 0};
    CHECK(test, jui_expr_next_path(all, &offset, &path) && path.length == 2);
    CHECK(test, jui_expr_next_path(all, &offset, &path) && path.length == 3);
    CHECK(test, !jui_expr_next_path(all, &offset, &path));
    code_length = 0;
}

CTEST_SUITE("expr",
            { "paths_are_listed", paths_are_listed },
            { "literals_and_paths", literals_and_paths },
            { "missing_and_container_paths", missing_and_container_paths },
            { "format_number_cases", format_number_cases },
            { "format_number_small_cases", format_number_small_cases },
            { "format_number_rejects_text", format_number_rejects_text },
            { "required_cases", required_cases },
            { "validation_result_turns_grouping_off", validation_result_turns_grouping_off },
            { "format_string_template", format_string_template },
            { "depth_limit", depth_limit },
            { "malformed_code", malformed_code },
            { "integers_round_half_away", integers_round_half_away })
