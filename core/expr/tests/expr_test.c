#include <string.h>

#include "ctest/ctest.h"
#include "core/expr/expr.h"

static JuiData data;
static JuiExpr expr;
static RecordsProgramWriter writer;
static uint8_t program[24576];
static uint32_t program_length;

static void op_text(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void op_string(const char *text) {
    op_text(records_op_string, text);
}

static void op_path(const char *text) {
    op_text(records_op_path, text);
}

static void emit_op(uint32_t code, uint32_t count) {
    records_program_emit(&writer, code, count, 0);
}

static void op_key_number(const char *key, double value) {
    op_string(key);
    records_program_number(&writer, value);
}

static JuiBytes finish(void) {
    program_length = records_program_finish(&writer, program, sizeof program);
    records_program_reset(&writer);
    JuiBytes bytes = {program, program_length};
    return bytes;
}

static JuiExprStatus run_at(JuiValue *value, uint32_t index) {
    JuiExprInput input = {finish(), &data, jui_data_root(&data, 0), index};
    return jui_expr_eval(&expr, input, value);
}

static JuiExprStatus run(JuiValue *value) {
    return run_at(value, 0);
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
    records_program_reset(&writer);
}


static int format_is(double number, int32_t decimals, int grouping, const char *expected) {
    JuiValue value;
    uint32_t pairs = 1;
    op_key_number("value", number);
    if (decimals >= 0) {
        op_key_number("decimals", decimals);
        pairs++;
    }
    if (grouping >= 0) {
        op_string("grouping");
        emit_op(grouping ? records_op_true : records_op_false, 0);
        pairs++;
    }
    emit_op(records_op_object, pairs);
    op_text(records_op_call, "formatNumber");
    return run(&value) == jui_expr_ok && text_is(value, expected);
}

static void literals_and_paths(ctest_t *test) {
    setup();
    JuiValue value;
    op_string("hello");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "hello"));
    op_path("/user/name");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Ann"));
    op_path("user/name");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Ann"));
    records_program_number(&writer, 2.5);
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "2.5"));
}

static void missing_and_container_paths(ctest_t *test) {
    setup();
    JuiValue value;
    op_path("/user/none");
    CHECK(test, run(&value) == jui_expr_ok && value.type == jui_type_null);
    op_path("/user");
    CHECK(test, run(&value) == jui_expr_ok && value.type == jui_type_node);
}

static void format_number_cases(ctest_t *test) {
    setup();
    CHECK(test, format_is(1234.567, 2, 1, "1,234.57"));
    CHECK(test, format_is(1234.567, 0, 0, "1235"));
    CHECK(test, format_is(1234.5, -1, -1, "1,234.5"));
    CHECK(test, format_is(-1234567.891, 1, 1, "-1,234,567.9"));
}

static void format_number_small_cases(ctest_t *test) {
    setup();
    CHECK(test, format_is(0.05, 2, 1, "0.05"));
    CHECK(test, format_is(-0.4, 0, 1, "0"));
    CHECK(test, format_is(2.5, 0, 1, "3"));
    CHECK(test, format_is(-2.5, 0, 1, "-3"));
    CHECK(test, format_is(1000, 2, 1, "1,000.00"));
    CHECK(test, format_is(0.123456789, -1, 1, "0.123"));
    CHECK(test, format_is(0.1 + 0.2, -1, 1, "0.3"));
}

static void format_number_rejects_text(ctest_t *test) {
    setup();
    JuiValue value;
    op_string("value");
    op_string("not_a_number");
    emit_op(records_op_object, 1);
    op_text(records_op_call, "formatNumber");
    CHECK_EQ_U64(test, run(&value), jui_expr_type_error);
    emit_op(records_op_object, 0);
    op_text(records_op_call, "noSuchFunction");
    CHECK_EQ_U64(test, run(&value), jui_expr_unknown_function);
}

static int required_of(void) {
    JuiValue value;
    emit_op(records_op_object, 1);
    op_text(records_op_call, "required");
    return run(&value) == jui_expr_ok && jui_expr_truthy(value);
}

static void required_cases(ctest_t *test) {
    setup();
    op_string("value");
    op_string("");
    CHECK(test, !required_of());
    op_string("value");
    op_path("/user/name");
    CHECK(test, required_of());
    op_string("value");
    op_path("/missing");
    CHECK(test, !required_of());
    op_string("value");
    emit_op(records_op_null, 0);
    CHECK(test, !required_of());
}

static void format_string_template(ctest_t *test) {
    setup();
    JuiValue value;
    op_string("Count: ");
    op_key_number("value", 42);
    op_string("grouping");
    emit_op(records_op_false, 0);
    emit_op(records_op_object, 2);
    op_text(records_op_call, "formatNumber");
    op_string(" (");
    emit_op(records_op_true, 0);
    op_string(")");
    emit_op(records_op_concat, 5);
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Count: 42 (true)"));
    op_string("value");
    op_string("Hi ");
    op_path("/user/name");
    records_program_number(&writer, 2.5);
    emit_op(records_op_concat, 3);
    emit_op(records_op_object, 1);
    op_text(records_op_call, "formatString");
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Hi Ann2.5"));
}

static void index_and_lists(ctest_t *test) {
    setup();
    JuiValue value;
    records_program_number(&writer, 1);
    emit_op(records_op_index, 0);
    CHECK(test, run_at(&value, 4) == jui_expr_ok && jui_expr_integer(value) == 5);
    op_string("a");
    op_string("b");
    emit_op(records_op_list, 2);
    CHECK(test, run(&value) == jui_expr_ok && value.type == jui_type_list && value.count == 2);
}

static void malformed_programs(ctest_t *test) {
    setup();
    JuiValue value;
    JuiExprInput input = {{program, 3}, &data, jui_data_root(&data, 0), 0};
    CHECK_EQ_U64(test, jui_expr_eval(&expr, input, &value), jui_expr_invalid);
    op_string("a");
    op_string("b");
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
    records_program_reset(&writer);
    records_program_number(&writer, 7);
    op_path("/a");
    op_string("x");
    op_path("b/c");
    emit_op(records_op_concat, 4);
    JuiBytes all = finish();
    uint32_t position = 0;
    JuiBytes path = {0, 0};
    CHECK(test, jui_expr_next_path(all, &position, &path) && path.length == 2);
    CHECK(test, jui_expr_next_path(all, &position, &path) && path.length == 3);
    CHECK(test, !jui_expr_next_path(all, &position, &path));
}

static int constant_matches(JuiValue value) {
    static uint8_t out[24576];
    JuiSpace space = {out, sizeof out};
    uint32_t length = jui_expr_constant(&expr, &data, value, space);
    return length > 0 && records_program_check(out, length, true);
}

static void constants_resolve_bindings(ctest_t *test) {
    setup();
    JuiValue value;
    op_string("name");
    op_string("pay");
    op_string("context");
    op_string("who");
    op_path("/user");
    op_string("total");
    records_program_number(&writer, 12.5);
    emit_op(records_op_object, 2);
    emit_op(records_op_object, 2);
    CHECK(test, run(&value) == jui_expr_ok && value.type == jui_type_object);
    CHECK(test, constant_matches(value));
    CHECK_EQ_U64(test, expr.writer.op_count, 11);
}

CTEST_SUITE("expr",
            { "paths_are_listed", paths_are_listed },
            { "literals_and_paths", literals_and_paths },
            { "missing_and_container_paths", missing_and_container_paths },
            { "format_number_cases", format_number_cases },
            { "format_number_small_cases", format_number_small_cases },
            { "format_number_rejects_text", format_number_rejects_text },
            { "required_cases", required_cases },
            { "format_string_template", format_string_template },
            { "index_and_lists", index_and_lists },
            { "malformed_programs", malformed_programs },
            { "integers_round_half_away", integers_round_half_away },
            { "constants_resolve_bindings", constants_resolve_bindings })
