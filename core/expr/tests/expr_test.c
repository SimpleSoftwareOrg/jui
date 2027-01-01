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

static JuiBytes finish(void) {
    program_length = records_program_finish(&writer, program, sizeof program);
    records_program_reset(&writer);
    JuiBytes bytes = {program, program_length};
    return bytes;
}

static JuiExprStatus run_input(JuiExprInput input, JuiValue *value) {
    JuiExprStatus status = jui_expr_start(&expr, input);
    return status == jui_expr_ok ? jui_expr_resume(&expr, input, value) : status;
}

static JuiExprStatus run_at(JuiValue *value, uint32_t index) {
    JuiExprInput input = {finish(), &data, jui_data_root(&data, 0), index};
    return run_input(input, value);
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
    JuiBytes path = {(const uint8_t *)"/user/name", strlen("/user/name")};
    JuiScalar name = {jui_kind_string, false, {0, 0}, {(const uint8_t *)"Ann", strlen("Ann")}};
    jui_data_init(&data);
    (void)jui_data_open(&data, 0);
    (void)jui_data_put(&data, 0, path, &name);
    records_program_reset(&writer);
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

static void calls_stop_and_take_an_answer(ctest_t *test) {
    setup();
    JuiValue value;
    op_string("Count: ");
    op_string("value");
    records_program_number(&writer, 42);
    emit_op(records_op_object, 1);
    op_text(records_op_call, "formatNumber");
    op_string("!");
    emit_op(records_op_concat, 3);
    JuiExprInput input = {finish(), &data, jui_data_root(&data, 0), 0};
    CHECK_EQ_U64(test, run_input(input, &value), jui_expr_call);
    CHECK(test, expr.called.length == strlen("formatNumber") && memcmp(expr.called.bytes, "formatNumber", expr.called.length) == 0);
    CHECK(test, expr.arguments.type == jui_type_object && expr.arguments.count == 2);
    JuiValue answer = expr.members[expr.arguments.first];
    CHECK_EQ_U64(test, jui_expr_answer(&expr, answer), jui_expr_ok);
    CHECK(test, jui_expr_resume(&expr, input, &value) == jui_expr_ok && text_is(value, "Count: value!"));
}

static void concat_joins_parts(ctest_t *test) {
    setup();
    JuiValue value;
    op_string("Hi ");
    op_path("/user/name");
    records_program_number(&writer, 2.5);
    op_string(" (");
    emit_op(records_op_true, 0);
    op_string(")");
    emit_op(records_op_concat, 6);
    CHECK(test, run(&value) == jui_expr_ok && text_is(value, "Hi Ann2.5 (true)"));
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

static const uint32_t most_values = records_program_values - 1;

static void numbers_from(uint32_t first, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        records_program_number(&writer, first + i);
    }
}

static bool counts_up(JuiValue list, uint32_t first, uint32_t count) {
    bool same = list.type == jui_type_list && list.count == count;
    for (uint32_t i = 0; same && i < count; i++) {
        same = jui_expr_integer(jui_expr_item(&expr, &data, list, i)) == (int32_t)(first + i);
    }
    return same;
}

static void a_list_fills_the_program(ctest_t *test) {
    setup();
    JuiValue value;
    numbers_from(0, most_values);
    emit_op(records_op_list, most_values);
    CHECK_EQ_U64(test, run(&value), jui_expr_ok);
    CHECK(test, counts_up(value, 0, most_values));
    CHECK_EQ_U64(test, jui_expr_room(&expr), jui_expr_member_cap - most_values);
}

static void lists_in_lists_keep_their_order(ctest_t *test) {
    static const uint32_t inner = 24;
    static const uint32_t lists = 10;
    setup();
    JuiValue value;
    for (uint32_t i = 0; i < lists; i++) {
        numbers_from(i * inner, inner);
        emit_op(records_op_list, inner);
    }
    emit_op(records_op_list, lists);
    CHECK_EQ_U64(test, run(&value), jui_expr_ok);
    CHECK_EQ_U64(test, value.count, lists);
    for (uint32_t i = 0; i < lists; i++) {
        CHECK(test, counts_up(jui_expr_item(&expr, &data, value, i), i * inner, inner));
    }
}

static void concat_fills_the_program(ctest_t *test) {
    setup();
    JuiValue value;
    JuiBytes text = {0, 0};
    op_string("<");
    for (uint32_t i = 0; i < most_values - 2; i++) {
        records_program_number(&writer, i % 10);
    }
    op_string(">");
    emit_op(records_op_concat, most_values);
    CHECK_EQ_U64(test, run(&value), jui_expr_ok);
    CHECK(test, jui_expr_text(&expr, value, &text) == jui_expr_ok && text.length == most_values);
    CHECK(test, memcmp(text.bytes, "<0123456789012", 14) == 0 && text.bytes[most_values - 1] == '>');
}

static void malformed_programs(ctest_t *test) {
    setup();
    JuiValue value;
    JuiExprInput input = {{program, 3}, &data, jui_data_root(&data, 0), 0};
    CHECK_EQ_U64(test, run_input(input, &value), jui_expr_invalid);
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
            { "calls_stop_and_take_an_answer", calls_stop_and_take_an_answer },
            { "concat_joins_parts", concat_joins_parts },
            { "index_and_lists", index_and_lists },
            { "a_list_fills_the_program", a_list_fills_the_program },
            { "lists_in_lists_keep_their_order", lists_in_lists_keep_their_order },
            { "concat_fills_the_program", concat_fills_the_program },
            { "malformed_programs", malformed_programs },
            { "integers_round_half_away", integers_round_half_away },
            { "constants_resolve_bindings", constants_resolve_bindings })
