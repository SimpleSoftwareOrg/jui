#include <string.h>

#include "ctest/ctest.h"
#include "core/eval/eval.h"

static JuiData data;
static JuiExpr expr;
static RecordsProgramWriter writer;
static uint8_t program[4096];
static uint32_t pairs;

typedef struct {
    double amount;
    const char *currency;
    int32_t decimals;
    int grouping;
    const char *expected;
} CurrencyCase;

static const CurrencyCase currency_cases[] = {
    {1500, "JPY", -1, -1, "\xc2\xa5" "1,500"},
    {1.234, "KWD", -1, -1, "KWD\xc2\xa0" "1.234"},
    {1500, "EUR", -1, -1, "\xe2\x82\xac" "1,500.00"},
    {1500, "JPY", 2, -1, "\xc2\xa5" "1,500.00"},
    {1500, "EUR", 0, -1, "\xe2\x82\xac" "1,500"},
    {1500, NULL, -1, -1, "$1,500.00"},
    {1500, "XXX", -1, -1, "XXX\xc2\xa0" "1,500.00"},
    {1500, "jpy", -1, -1, "\xc2\xa5" "1,500"},
    {-1500, "JPY", -1, -1, "-\xc2\xa5" "1,500"},
    {1500.6, "JPY", -1, -1, "\xc2\xa5" "1,501"},
    {1500, "JPY", -1, 0, "\xc2\xa5" "1500"},
    {1500, "EUR", -1, 0, "\xe2\x82\xac" "1500.00"},
    {1234.567, "KWD", -1, 0, "KWD\xc2\xa0" "1234.567"},
};

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void add_key(const char *name) {
    text_op(records_op_string, name);
    pairs++;
}

static void put_args(const CurrencyCase *row) {
    records_program_reset(&writer);
    pairs = 0;
    add_key("value");
    records_program_number(&writer, row->amount);
    if (row->currency != NULL) {
        add_key("currency");
        text_op(records_op_string, row->currency);
    }
    if (row->decimals >= 0) {
        add_key("decimals");
        records_program_number(&writer, row->decimals);
    }
    if (row->grouping >= 0) {
        add_key("grouping");
        records_program_emit(&writer, row->grouping ? records_op_true : records_op_false, 0, 0);
    }
}

static int text_is(JuiValue value, const char *expected) {
    JuiBytes text = {0, 0};
    if (value.type != jui_type_string || jui_expr_text(&expr, value, &text) != jui_expr_ok) {
        return 0;
    }
    return text.length == strlen(expected) && memcmp(text.bytes, expected, text.length) == 0;
}

static int check_case(const CurrencyCase *row, const char *call_name) {
    JuiValue result;
    put_args(row);
    records_program_emit(&writer, records_op_object, pairs, 0);
    text_op(records_op_call, call_name);
    uint32_t length = records_program_finish(&writer, program, sizeof program);
    JuiExprInput input = {{program, length}, &data, jui_data_root(&data, 0), 0};
    return jui_eval(&expr, input, &result) == jui_expr_ok && text_is(result, row->expected);
}

static void currency_uses_minor_digits(ctest_t *test) {
    jui_data_init(&data);
    (void)jui_data_open(&data, 0);
    for (size_t i = 0; i < sizeof currency_cases / sizeof currency_cases[0]; i++) {
        CHECK(test, check_case(&currency_cases[i], "formatCurrency"));
    }
}

static void minor_units_still_move_point(ctest_t *test) {
    jui_data_init(&data);
    (void)jui_data_open(&data, 0);
    const CurrencyCase eur = {25047, "EUR", -1, -1, "\xe2\x82\xac" "250.47"};
    const CurrencyCase jpy = {1500, "JPY", -1, -1, "\xc2\xa5" "1,500"};
    const CurrencyCase kwd = {1234, "KWD", -1, -1, "KWD\xc2\xa0" "1.234"};
    CHECK(test, check_case(&eur, "formatMinorUnits"));
    CHECK(test, check_case(&jpy, "formatMinorUnits"));
    CHECK(test, check_case(&kwd, "formatMinorUnits"));
}

CTEST_SUITE("format_currency",
            { "currency_uses_minor_digits", currency_uses_minor_digits },
            { "minor_units_still_move_point", minor_units_still_move_point })
