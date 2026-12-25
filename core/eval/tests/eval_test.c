#include <string.h>

#include "ctest/ctest.h"
#include "core/eval/eval.h"

static JuiData data;
static JuiExpr expr;
static RecordsProgramWriter writer;
static uint8_t program[24576];
static uint32_t pairs;
static const uint32_t emails = 10;
static const uint32_t most_numbers = 177;

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void begin(void) {
    records_program_reset(&writer);
    pairs = 0;
}

static void key(const char *name) {
    text_op(records_op_string, name);
    pairs++;
}

static void with_text(const char *name, const char *value) {
    key(name);
    text_op(records_op_string, value);
}

static void with_number(const char *name, double value) {
    key(name);
    records_program_number(&writer, value);
}

static void with_flag(const char *name, int value) {
    key(name);
    records_program_emit(&writer, value ? records_op_true : records_op_false, 0, 0);
}

static void with_path(const char *name, const char *path) {
    key(name);
    text_op(records_op_path, path);
}

static void put_text(const char *path, const char *text) {
    JuiScalar scalar = {jui_kind_string, false, {0, 0}, {(const uint8_t *)text, (uint32_t)strlen(text)}};
    JuiBytes where = {(const uint8_t *)path, (uint32_t)strlen(path)};
    jui_data_put(&data, 0, where, &scalar);
}

static void reset_model(void) {
    jui_data_init(&data);
    jui_data_open(&data, 0);
    put_text("/amount", "1234.5");
    put_text("/travelers", "3");
    put_text("/blank", "   ");
    put_text("/when", "2026-09-04T23:30:00-05:00");
}

static JuiExprStatus call(const char *name, uint32_t index, JuiValue *result) {
    records_program_emit(&writer, records_op_object, pairs, 0);
    text_op(records_op_call, name);
    uint32_t length = records_program_finish(&writer, program, sizeof program);
    JuiExprInput input = {{program, length}, &data, jui_data_root(&data, 0), index};
    return jui_eval(&expr, input, result);
}

static int text_is(JuiValue value, const char *expected) {
    JuiBytes text = {0, 0};
    if (value.type != jui_type_string || jui_expr_text(&expr, value, &text) != jui_expr_ok) {
        return 0;
    }
    return text.length == strlen(expected) && memcmp(text.bytes, expected, text.length) == 0;
}

static int valid_is(JuiValue value, int expected) {
    JuiBytes name = {(const uint8_t *)"valid", 5};
    JuiValue valid = jui_expr_key(&expr, &data, value, name);
    return valid.type == jui_type_bool && valid.flag == (expected != 0);
}

static int reason_has(const char *text) {
    JuiBytes reason = jui_eval_reason();
    size_t width = strlen(text);
    for (size_t i = 0; i + width <= reason.length; i++) {
        if (memcmp(reason.bytes + i, text, width) == 0) {
            return 1;
        }
    }
    return 0;
}

static void checks_return_validation_results(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_text("value", "hello");
    CHECK_EQ_U64(test, call("required", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 1));
    begin();
    with_text("value", "");
    CHECK_EQ_U64(test, call("required", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 0));
    begin();
    with_path("value", "/travelers");
    with_number("min", 1);
    with_number("max", 10);
    CHECK_EQ_U64(test, call("numeric", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 1));
    begin();
    with_path("value", "/blank");
    CHECK_EQ_U64(test, call("numeric", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 0));
    begin();
    with_text("value", "hello");
    with_number("min", 3);
    with_number("max", 4);
    CHECK_EQ_U64(test, call("length", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 0));
}

static void email_reports_a_code(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_text("value", "user@example.com");
    CHECK_EQ_U64(test, call("email", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 1));
    begin();
    with_text("value", "test@test.c");
    CHECK_EQ_U64(test, call("email", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 0));
    JuiBytes name = {(const uint8_t *)"code", 4};
    CHECK(test, text_is(jui_expr_key(&expr, &data, result, name), "INVALID_EMAIL"));
}

static void numbers_and_currency_format(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_number("value", 1234.567);
    with_number("decimals", 2);
    with_flag("grouping", 1);
    CHECK_EQ_U64(test, call("formatNumber", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "1,234.57"));
    begin();
    with_path("value", "/amount");
    with_text("currency", "USD");
    with_number("decimals", 2);
    CHECK_EQ_U64(test, call("formatCurrency", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "$1,234.50"));
    begin();
    with_number("value", -3);
    with_text("currency", "chf");
    CHECK_EQ_U64(test, call("formatCurrency", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "-CHF\xc2\xa0" "3.00"));
    begin();
    with_path("value", "/blank");
    CHECK_EQ_U64(test, call("formatNumber", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, ""));
}

static int minor_is(double number, const char *currency, int32_t decimals, const char *expected) {
    JuiValue result;
    begin();
    with_number("value", number);
    with_text("currency", currency);
    if (decimals >= 0) {
        with_number("decimals", decimals);
    }
    return call("formatMinorUnits", 0, &result) == jui_expr_ok && text_is(result, expected);
}

static void an_amount_in_minor_units_formats(ctest_t *test) {
    reset_model();
    CHECK(test, minor_is(25047, "EUR", -1, "\xe2\x82\xac" "250.47"));
    CHECK(test, minor_is(-5, "usd", -1, "-$0.05"));
    CHECK(test, minor_is(0, "EUR", -1, "\xe2\x82\xac" "0.00"));
    CHECK(test, minor_is(123456789, "GBP", -1, "\xc2\xa3" "1,234,567.89"));
    CHECK(test, minor_is(1500, "jpy", -1, "\xc2\xa5" "1,500"));
    CHECK(test, minor_is(1500, "XPF", -1, "XPF\xc2\xa0" "1,500"));
    CHECK(test, minor_is(1234, "KWD", -1, "KWD\xc2\xa0" "1.234"));
    CHECK(test, minor_is(1234, "BHD", -1, "BHD\xc2\xa0" "1.234"));
    CHECK(test, minor_is(25047, "EUR", 0, "\xe2\x82\xac" "250"));
}

static void an_amount_with_many_decimals_rounds(ctest_t *test) {
    reset_model();
    CHECK(test, minor_is(0.00000000000000001, "EUR", 0, "\xe2\x82\xac" "0"));
    CHECK(test, minor_is(0.00000000000000001, "LYD", 1, "LYD\xc2\xa0" "0.0"));
    CHECK(test, minor_is(0.00000000000000001, "ILS", -1, "\xe2\x82\xaa" "0.00"));
}

static uint32_t bit_of(const char *name) {
    return jui_eval_function_bit((JuiBytes){(const uint8_t *)name, (uint32_t)strlen(name)});
}

static void every_function_is_local_by_default(ctest_t *test) {
    CHECK_EQ_U64(test, bit_of("required"), 1);
    CHECK_EQ_U64(test, (uint64_t)bit_of("not") * 2 - 1, jui_route_all_local);
}

static int format_is(double number, int32_t decimals, int grouping, const char *expected) {
    JuiValue result;
    begin();
    with_number("value", number);
    if (decimals >= 0) {
        with_number("decimals", decimals);
    }
    if (grouping >= 0) {
        with_flag("grouping", grouping);
    }
    return call("formatNumber", 0, &result) == jui_expr_ok && text_is(result, expected);
}

static void numbers_round_group_and_trim(ctest_t *test) {
    reset_model();
    CHECK(test, format_is(1234.567, 2, 1, "1,234.57"));
    CHECK(test, format_is(1234.567, 0, 0, "1235"));
    CHECK(test, format_is(1234.5, -1, -1, "1,234.5"));
    CHECK(test, format_is(-1234567.891, 1, 1, "-1,234,567.9"));
    CHECK(test, format_is(1000, 2, 1, "1,000.00"));
}

static void small_numbers_format(ctest_t *test) {
    reset_model();
    CHECK(test, format_is(0.05, 2, 1, "0.05"));
    CHECK(test, format_is(-0.4, 0, 1, "0"));
    CHECK(test, format_is(2.5, 0, 1, "3"));
    CHECK(test, format_is(-2.5, 0, 1, "-3"));
    CHECK(test, format_is(0.123456789, -1, 1, "0.123"));
    CHECK(test, format_is(0.1 + 0.2, -1, 1, "0.3"));
}

static void text_is_no_number(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_text("value", "not_a_number");
    CHECK_EQ_U64(test, call("formatNumber", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, ""));
}

static void required_reads_bindings(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_path("value", "/travelers");
    CHECK_EQ_U64(test, call("required", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 1));
    begin();
    with_path("value", "/missing");
    CHECK_EQ_U64(test, call("required", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 0));
    begin();
    key("value");
    records_program_emit(&writer, records_op_null, 0, 0);
    CHECK_EQ_U64(test, call("required", 0, &result), jui_expr_ok);
    CHECK(test, valid_is(result, 0));
}

static void dates_format(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_path("value", "/when");
    with_text("format", "yyyy-MM-dd HH:mm EEEE MMM a h");
    CHECK_EQ_U64(test, call("formatDate", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "2026-09-04 23:30 Friday Sep PM 11"));
    begin();
    with_path("value", "/when");
    with_text("format", "ISO");
    CHECK_EQ_U64(test, call("formatDate", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "2026-09-05T04:30:00.000Z"));
    begin();
    with_text("value", "2026-02-30");
    with_text("format", "yyyy");
    CHECK_EQ_U64(test, call("formatDate", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, ""));
}

static void a_pattern_repeats_and_mixes_its_letters(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_text("value", "2026-09-04T00:05:07");
    with_text("format", "yy yyy M MMMM d E H hh ss a 100% x");
    CHECK_EQ_U64(test, call("formatDate", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "26 26y 9 September 4 Fri 0 12 07 AM 100% x"));
    begin();
    with_text("value", "0005-03-09");
    with_text("format", "yy yyyy MM dd");
    CHECK_EQ_U64(test, call("formatDate", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "5 5 03 09"));
}

static void pluralize_picks_a_category(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_number("value", 0);
    with_text("zero", "No items");
    with_text("one", "1 item");
    with_text("other", "{n} items");
    CHECK_EQ_U64(test, call("pluralize", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "No items"));
    begin();
    with_path("value", "/travelers");
    with_text("one", "traveler");
    with_text("other", "travelers");
    CHECK_EQ_U64(test, call("pluralize", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "travelers"));
}

static void logic_coerces_validation_results(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    key("values");
    with_text("value", "x");
    records_program_emit(&writer, records_op_object, 1, 0);
    text_op(records_op_call, "required");
    pairs -= 1;
    text_op(records_op_string, "TRUE");
    records_program_emit(&writer, records_op_list, 2, 0);
    CHECK_EQ_U64(test, call("and", 0, &result), jui_expr_ok);
    CHECK(test, result.type == jui_type_bool && result.flag);
    begin();
    key("values");
    records_program_emit(&writer, records_op_true, 0, 0);
    records_program_emit(&writer, records_op_list, 1, 0);
    CHECK_EQ_U64(test, call("or", 0, &result), jui_expr_type_error);
    CHECK(test, reason_has("at least 2 values"));
    begin();
    with_text("value", "hello");
    CHECK_EQ_U64(test, call("not", 0, &result), jui_expr_ok);
    CHECK(test, result.type == jui_type_bool && result.flag);
}

static void failures_explain_themselves(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    with_text("url", "javascript:alert(1)");
    CHECK_EQ_U64(test, call("openUrl", 0, &result), jui_expr_type_error);
    CHECK(test, reason_has("Unsupported URL scheme: javascript"));
    begin();
    with_text("url", "https://example.com");
    CHECK_EQ_U64(test, call("openUrl", 0, &result), jui_expr_ok);
    CHECK(test, result.type == jui_type_null);
    begin();
    CHECK_EQ_U64(test, call("noSuchFn", 0, &result), jui_expr_unknown_function);
    CHECK(test, reason_has("noSuchFn"));
    static char long_name[201];
    memset(long_name, 'x', 200);
    begin();
    CHECK_EQ_U64(test, call(long_name, 0, &result), jui_expr_unknown_function);
    CHECK_EQ_U64(test, jui_eval_reason().length, 192);
    begin();
    records_program_number(&writer, 0);
    records_program_emit(&writer, records_op_index, 0, 0);
    uint32_t length = records_program_finish(&writer, program, sizeof program);
    JuiExprInput input = {{program, length}, &data, jui_data_root(&data, 0), jui_expr_no_item};
    CHECK_EQ_U64(test, jui_eval(&expr, input, &result), jui_expr_no_template);
    CHECK(test, reason_has("@index function can only be evaluated"));
}

static void format_string_writes_json(ctest_t *test) {
    JuiValue result;
    reset_model();
    put_text("/person/name", "Ada");
    begin();
    key("value");
    records_program_number(&writer, 1);
    text_op(records_op_string, "a\"b");
    records_program_emit(&writer, records_op_true, 0, 0);
    records_program_emit(&writer, records_op_null, 0, 0);
    text_op(records_op_string, "k");
    text_op(records_op_string, "v\n\x01");
    records_program_emit(&writer, records_op_object, 1, 0);
    records_program_emit(&writer, records_op_list, 5, 0);
    CHECK_EQ_U64(test, call("formatString", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "[1,\"a\\\"b\",true,null,{\"k\":\"v\\n\\u0001\"}]"));
    begin();
    with_path("value", "/person");
    CHECK_EQ_U64(test, call("formatString", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "{\"name\":\"Ada\"}"));
    begin();
    key("value");
    text_op(records_op_string, "who: ");
    text_op(records_op_path, "/person");
    records_program_emit(&writer, records_op_concat, 2, 0);
    CHECK_EQ_U64(test, call("formatString", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "who: {\"name\":\"Ada\"}"));
}

static void format_string_joins_text_and_calls(ctest_t *test) {
    JuiValue result;
    reset_model();
    begin();
    key("value");
    text_op(records_op_string, "Count: ");
    text_op(records_op_string, "value");
    records_program_number(&writer, 42);
    text_op(records_op_string, "grouping");
    records_program_emit(&writer, records_op_false, 0, 0);
    records_program_emit(&writer, records_op_object, 2, 0);
    text_op(records_op_call, "formatNumber");
    text_op(records_op_string, " for ");
    text_op(records_op_path, "/travelers");
    records_program_number(&writer, 2.5);
    records_program_emit(&writer, records_op_true, 0, 0);
    records_program_emit(&writer, records_op_concat, 6, 0);
    CHECK_EQ_U64(test, call("formatString", 0, &result), jui_expr_ok);
    CHECK(test, text_is(result, "Count: 42 for 32.5true"));
}

static uint32_t emails_after(uint32_t numbers) {
    records_program_reset(&writer);
    for (uint32_t i = 0; i < numbers; i++) {
        records_program_number(&writer, i);
    }
    for (uint32_t i = 0; i < emails; i++) {
        text_op(records_op_string, "value");
        text_op(records_op_string, "test@test.c");
        records_program_emit(&writer, records_op_object, 1, 0);
        text_op(records_op_call, "email");
    }
    records_program_emit(&writer, records_op_list, numbers + emails, 0);
    return records_program_finish(&writer, program, sizeof program);
}

static JuiExprStatus evaluate(uint32_t length, JuiValue *result) {
    JuiExprInput input = {{program, length}, &data, jui_data_root(&data, 0), 0};
    return jui_eval(&expr, input, result);
}

static void answers_and_waiting_values_share_the_room(ctest_t *test) {
    JuiValue result;
    JuiValue entry;
    JuiBytes name = {(const uint8_t *)"code", 4};
    reset_model();
    CHECK_EQ_U64(test, evaluate(emails_after(most_numbers), &result), jui_expr_ok);
    jui_expr_item_raw(&expr, &data, &result, most_numbers - 1, &entry);
    CHECK_EQ_U64(test, jui_expr_integer_raw(&entry), most_numbers - 1);
    jui_expr_item_raw(&expr, &data, &result, most_numbers, &entry);
    jui_expr_key_raw(&expr, &data, &entry, &name, &entry);
    CHECK(test, text_is(entry, "INVALID_EMAIL"));
    jui_expr_item_raw(&expr, &data, &result, most_numbers + emails - 1, &entry);
    jui_expr_key_raw(&expr, &data, &entry, &name, &entry);
    CHECK(test, text_is(entry, "INVALID_EMAIL"));
    CHECK_EQ_U64(test, evaluate(emails_after(most_numbers + 1), &result), jui_expr_full);
}

static void a_kept_list_gives_way(ctest_t *test) {
    JuiValue result;
    JuiValue list;
    JuiBytes bytes = {program, 0};
    reset_model();
    records_program_reset(&writer);
    for (uint32_t i = 0; i < most_numbers; i++) {
        records_program_number(&writer, i);
    }
    records_program_emit(&writer, records_op_list, most_numbers, 0);
    bytes.length = records_program_finish(&writer, program, sizeof program);
    CHECK_EQ_U64(test, evaluate(bytes.length, &result), jui_expr_ok);
    jui_expr_keep(&expr, bytes, result);
    CHECK(test, jui_expr_kept(&expr, bytes, &list) && list.first == result.first && list.count == most_numbers);
    begin();
    with_text("value", "user@example.com");
    static uint8_t second[256];
    records_program_emit(&writer, records_op_object, pairs, 0);
    text_op(records_op_call, "email");
    JuiExprInput input = {{second, records_program_finish(&writer, second, sizeof second)}, &data, jui_data_root(&data, 0), 0};
    CHECK_EQ_U64(test, jui_eval(&expr, input, &result), jui_expr_ok);
    CHECK(test, jui_expr_kept(&expr, bytes, &list) && jui_expr_integer(jui_expr_item(&expr, &data, list, most_numbers - 1)) == (int32_t)most_numbers - 1);
    CHECK_EQ_U64(test, evaluate(emails_after(most_numbers), &result), jui_expr_ok);
    CHECK(test, !jui_expr_kept(&expr, bytes, &list));
}

CTEST_SUITE("eval",
            { "checks_return_validation_results", checks_return_validation_results },
            { "email_reports_a_code", email_reports_a_code },
            { "numbers_and_currency_format", numbers_and_currency_format },
            { "an_amount_with_many_decimals_rounds", an_amount_with_many_decimals_rounds },
            { "every_function_is_local_by_default", every_function_is_local_by_default },
            { "an_amount_in_minor_units_formats", an_amount_in_minor_units_formats },
            { "numbers_round_group_and_trim", numbers_round_group_and_trim },
            { "small_numbers_format", small_numbers_format },
            { "text_is_no_number", text_is_no_number },
            { "required_reads_bindings", required_reads_bindings },
            { "format_string_joins_text_and_calls", format_string_joins_text_and_calls },
            { "dates_format", dates_format },
            { "a_pattern_repeats_and_mixes_its_letters", a_pattern_repeats_and_mixes_its_letters },
            { "pluralize_picks_a_category", pluralize_picks_a_category },
            { "logic_coerces_validation_results", logic_coerces_validation_results },
            { "failures_explain_themselves", failures_explain_themselves },
            { "format_string_writes_json", format_string_writes_json },
            { "answers_and_waiting_values_share_the_room", answers_and_waiting_values_share_the_room },
            { "a_kept_list_gives_way", a_kept_list_gives_way })
