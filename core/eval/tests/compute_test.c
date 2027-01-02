#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "core/eval/eval.h"

static JuiData data;
static JuiExpr expr;
static RecordsProgramWriter writer;
static uint8_t program[24576];
static const char *place;
static const int64_t most_mantissa = 99999999999999999;

static void text_op(uint32_t code, const char *text, size_t length) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)length);
}

static void emit(uint32_t code, uint32_t count) {
    records_program_emit(&writer, code, count, 0);
}

static size_t word_length(const char *text) {
    return strcspn(text, " ,:()[]{}");
}

static int take(char letter) {
    while (*place == ' ' || *place == ',') {
        place++;
    }
    int found = *place == letter;
    place += found;
    return found;
}

static void expression(void);

static uint32_t members(char end, int named) {
    uint32_t count = 0;
    while (!take(end) && *place != 0) {
        if (named) {
            size_t length = word_length(place);
            text_op(records_op_string, place, length);
            place += length;
            (void)take(':');
        }
        expression();
        count++;
    }
    return count;
}

static void quoted(void) {
    size_t length = strcspn(place, "'");
    text_op(records_op_string, place, length);
    place += length + 1;
}

static void word(void) {
    const char *start = place;
    size_t length = word_length(place);
    place += length;
    if (take('(')) {
        uint32_t count = members(')', 1);
        emit(records_op_object, count);
        text_op(records_op_call, start, length);
    } else if (*start == '/') {
        text_op(records_op_path, start, length);
    } else if (*start == 't' || *start == 'f') {
        emit(*start == 't' ? records_op_true : records_op_false, 0);
    } else if (*start == 'n') {
        emit(records_op_null, 0);
    } else {
        records_program_number(&writer, strtod(start, NULL));
    }
}

static void expression(void) {
    if (take('[')) {
        uint32_t count = members(']', 0);
        emit(records_op_list, count);
    } else if (take('{')) {
        uint32_t count = members('}', 1);
        emit(records_op_object, count);
    } else if (take('\'')) {
        quoted();
    } else {
        word();
    }
}

static const char *text_of(const JuiValue *value) {
    static char written[256];
    JuiBytes text = {0, 0};
    if (value->type == jui_type_string && value->text.length == 0) {
        return "?";
    }
    if (value->type == jui_type_null || value->type == jui_type_absent) {
        return "?";
    }
    if (jui_expr_text(&expr, *value, &text) != jui_expr_ok || text.length >= sizeof written) {
        return "!";
    }
    memcpy(written, text.bytes, text.length);
    written[text.length] = 0;
    return written;
}

static const char *said(const char *written) {
    JuiValue result;
    records_program_reset(&writer);
    place = written;
    expression();
    uint32_t length = records_program_finish(&writer, program, sizeof program);
    JuiExprInput input = {{program, length}, &data, jui_data_root(&data, 0), 0};
    return length > 0 && jui_eval(&expr, input, &result) == jui_expr_ok ? text_of(&result) : "failed";
}

static void put(const char *path, const JuiScalar *value) {
    (void)jui_data_put(&data, 0, (JuiBytes){(const uint8_t *)path, (uint32_t)strlen(path)}, value);
}

static void put_number(const char *path, int64_t mantissa, uint32_t scale) {
    JuiScalar value = {jui_kind_number, false, {mantissa, scale}, {0, 0}};
    put(path, &value);
}

static void put_text(const char *path, const char *text) {
    JuiScalar value = {jui_kind_string, false, {0, 0}, {(const uint8_t *)text, (uint32_t)strlen(text)}};
    put(path, &value);
}

static void put_flag(const char *path, bool flag) {
    JuiScalar value = {jui_kind_bool, flag, {0, 0}, {0, 0}};
    put(path, &value);
}

static void put_kind(const char *path, JuiKind kind) {
    JuiScalar value = {kind, false, {0, 0}, {0, 0}};
    put(path, &value);
}

static void costs(void) {
    jui_data_init(&data);
    (void)jui_data_open(&data, 0);
    put_kind("/empty", jui_kind_array);
    put_kind("/costs", jui_kind_array);
    put_number("/costs/0/cents", 12050, 0);
    put_text("/costs/0/state", "paid");
    put_text("/costs/0/day", "2026-12-24");
    put_flag("/costs/0/open", false);
    put_number("/costs/1/cents", 8000, 0);
    put_text("/costs/1/state", "open");
    put_text("/costs/1/day", "2026-11-30");
    put_flag("/costs/1/open", true);
    put_number("/costs/2/cents", 5, 0);
    put_text("/costs/2/state", "paid");
    put_text("/costs/2/day", "2026-12-02");
    put_flag("/costs/2/open", true);
    put_number("/income", 60000, 0);
    put_number("/large", INT64_MAX / 2, 0);
    put_number("/huge", INT64_MAX, 0);
    put_number("/least", INT64_MIN, 0);
    put_text("/typed", "250");
    put_text("/nothing", "");
}

static void says(ctest_t *test, const char *written, const char *expected) {
    const char *found = said(written);
    bool same = strcmp(found, expected) == 0;
    CHECK(test, same);
    if (!same) {
        printf("%s says %s, not %s\n", written, found, expected);
    }
}

typedef struct {
    const char *written;
    const char *expected;
} Case;

static void all_say(ctest_t *test, const Case *cases, size_t count) {
    costs();
    for (size_t i = 0; i < count; i++) {
        says(test, cases[i].written, cases[i].expected);
    }
}

static void whole_numbers_are_exact(ctest_t *test) {
    static const Case cases[] = {
        {"juiAdd(a:/income,b:5)", "60005"},
        {"juiSubtract(a:5,b:/income)", "-59995"},
        {"juiSubtract(a:-5,b:-7)", "2"},
        {"juiMultiply(a:-12,b:3)", "-36"},
        {"juiMultiply(a:0,b:/income)", "0"},
        {"juiAdd(a:0.1,b:0.2)", "0.3"},
        {"juiMultiply(a:1.5,b:1.5)", "2.25"},
        {"juiAdd(a:/typed,b:1)", "251"},
        {"juiAdd(b:1,a:juiMultiply(b:/income,a:2))", "120001"},
        {"juiAdd(a:/large,b:0)", "4611686018427387903"},
        {"juiSubtract(a:0,b:/large)", "-4611686018427387903"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void a_quotient_rounds_once_half_away_from_zero(ctest_t *test) {
    static const Case cases[] = {
        {"juiDivide(a:5,b:2)", "3"},
        {"juiDivide(a:-5,b:2)", "-3"},
        {"juiDivide(a:5,b:-2)", "-3"},
        {"juiDivide(a:-5,b:-2)", "3"},
        {"juiDivide(a:7,b:3)", "2"},
        {"juiDivide(a:8,b:3)", "3"},
        {"juiDivide(a:0,b:3)", "0"},
        {"juiDivide(a:1,b:3,decimals:6)", "0.333333"},
        {"juiDivide(a:2,b:3,decimals:2)", "0.67"},
        {"juiDivide(a:1.5,b:0.25)", "6"},
        {"juiDivide(a:1,b:0.3,decimals:1)", "3.3"},
        {"juiShare(part:25,whole:200)", "13"},
        {"juiShare(part:25,whole:200,decimals:1)", "12.5"},
        {"juiShare(part:-25,whole:200)", "-13"},
        {"juiShare(part:149,whole:300,decimals:0)", "50"},
        {"juiShare(part:/costs/1/cents,whole:/income,decimals:2)", "13.33"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void what_is_not_known_stays_not_known(ctest_t *test) {
    static const Case cases[] = {
        {"juiAdd(a:/gone,b:1)", "?"},
        {"juiAdd(a:1)", "?"},
        {"juiAdd(a:null,b:1)", "?"},
        {"juiAdd(a:true,b:1)", "?"},
        {"juiAdd(a:'five',b:1)", "?"},
        {"juiAdd(a:/nothing,b:1)", "?"},
        {"juiAdd(a:/costs,b:1)", "?"},
        {"juiAdd(a:juiAdd(a:/large,b:/large),b:0)", "?"},
        {"juiAdd(a:/huge,b:1)", "?"},
        {"juiSubtract(a:/huge,b:/huge)", "?"},
        {"juiAdd(a:/least,b:/huge)", "?"},
        {"juiAdd(a:/least,b:1)", "?"},
        {"juiSubtract(a:1,b:/least)", "?"},
        {"juiMultiply(a:/large,b:3)", "?"},
        {"juiMultiply(a:-3,b:/large)", "?"},
        {"juiMultiply(a:0.0000000001,b:0.0000000001)", "?"},
        {"juiDivide(a:1,b:0)", "?"},
        {"juiDivide(a:0,b:0)", "?"},
        {"juiDivide(a:/large,b:1,decimals:1)", "?"},
        {"juiDivide(a:1,b:3,decimals:7)", "?"},
        {"juiShare(part:/large,whole:/large)", "?"},
        {"juiShare(part:1,whole:0)", "?"},
        {"juiAdd(a:juiDivide(a:1,b:0),b:1)", "?"},
        {"juiMultiply(a:0,b:/gone)", "?"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void values_compare(ctest_t *test) {
    static const Case cases[] = {
        {"juiEqual(a:5,b:5)", "true"},
        {"juiEqual(a:0.5,b:'0.50')", "true"},
        {"juiEqual(a:'paid',b:/costs/0/state)", "true"},
        {"juiEqual(a:'paid',b:/costs/1/state)", "false"},
        {"juiEqual(a:'007',b:'7')", "false"},
        {"juiEqual(a:'open',b:5)", "false"},
        {"juiEqual(a:true,b:/costs/1/open)", "true"},
        {"juiEqual(a:false,b:true)", "false"},
        {"juiEqual(a:true,b:1)", "false"},
        {"juiEqual(a:/gone,b:5)", "?"},
        {"juiEqual(a:/costs,b:/costs)", "?"},
        {"juiLess(a:-1,b:0)", "true"},
        {"juiLess(a:0,b:0)", "false"},
        {"juiGreater(a:0.2,b:0.10)", "true"},
        {"juiAtLeast(a:3,b:3)", "true"},
        {"juiAtLeast(a:2,b:3)", "false"},
        {"juiAtMost(a:3,b:3)", "true"},
        {"juiAtMost(a:4,b:3)", "false"},
        {"juiLess(a:'9',b:'10')", "false"},
        {"juiLess(a:'2026-12-02',b:/costs/0/day)", "true"},
        {"juiLess(a:'21:30',b:'21:3')", "false"},
        {"juiLess(a:'open',b:5)", "?"},
        {"juiLess(a:/gone,b:5)", "?"},
        {"juiAtLeast(a:5,b:/gone)", "?"},
        {"juiLess(a:/large,b:0.5)", "?"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void size_and_letters_do_not_mix(ctest_t *test) {
    static const Case cases[] = {
        {"juiLess(a:'9',b:10)", "true"}, {"juiLess(a:juiAdd(a:'9',b:0),b:juiAdd(a:'10',b:0))", "true"}, {"juiEqual(a:/huge,b:1)", "?"},
        {"juiEqual(a:/huge,b:/huge)", "?"}, {"juiEqual(a:juiAdd(a:/large,b:/large),b:1)", "?"},
        {"juiEqual(a:juiDivide(a:500000000000000000,b:1,decimals:1),b:3)", "?"}, {"juiAdd(a:/large,b:1)", "?"}, {"juiAdd(a:/large,b:/large)", "?"},
        {"juiDivide(a:500000000000000000,b:1,decimals:1)", "?"}, {"juiSum(values:[/large,1])", "?"}, {"juiSmallest(values:['10','1a','9'])", "10"},
        {"juiSmallest(values:['9','1a','10'])", "10"}, {"juiLargest(values:['10','1a','9'])", "9"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void a_value_is_chosen(ctest_t *test) {
    static const Case cases[] = {
        {"juiChoose(if:juiLess(a:1,b:2),then:'yes',else:'no')", "yes"},
        {"juiChoose(if:false,then:'yes',else:'no')", "no"},
        {"juiChoose(if:/gone,then:'yes',else:'no')", "?"},
        {"juiChoose(if:juiLess(a:/gone,b:2),then:'yes',else:'no',unknown:'not known')", "not known"},
        {"juiChoose(if:true,else:'no')", "?"},
        {"juiPick(value:/costs/0/state,from:{paid:'Paid',open:'Still open'})", "Paid"},
        {"juiPick(value:3,from:{1:'one',3:'three'})", "three"},
        {"juiPick(value:'lost',from:{paid:'Paid'},otherwise:'Look')", "Look"},
        {"juiPick(value:'lost',from:{paid:'Paid'})", "?"},
        {"juiPick(value:/gone,from:{paid:'Paid'},otherwise:'Look')", "?"},
        {"juiPick(value:/nothing,from:/costs/0,otherwise:'Look')", "Look"},
        {"juiPick(value:'state',from:/costs/0)", "paid"},
        {"juiKnown(value:0,otherwise:'not known')", "0"},
        {"juiKnown(value:/gone,otherwise:'not known')", "not known"},
        {"juiKnown(value:/nothing,otherwise:'not known')", "not known"},
        {"juiKnown(value:false,otherwise:'not known')", "false"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void a_list_is_counted_and_summed(ctest_t *test) {
    static const Case cases[] = {
        {"juiSum(values:/costs,field:'cents')", "20055"},
        {"juiSum(values:/costs,field:'cents',where:'state',is:'paid')", "12055"},
        {"juiSum(values:/costs,field:'cents',where:'open')", "8005"},
        {"juiSum(values:/costs,field:'cents',where:'open',is:false)", "12050"},
        {"juiSum(values:/costs,field:'cents',where:'state',is:'lost')", "0"},
        {"juiSum(values:/empty,field:'cents')", "0"},
        {"juiSum(values:[/income,-1,0.5])", "59999.5"},
        {"juiSum(values:[])", "0"},
        {"juiCount(values:/costs)", "3"},
        {"juiCount(values:/costs,where:'state',is:'paid')", "2"},
        {"juiCount(values:/empty)", "0"},
        {"juiSmallest(values:/costs,field:'cents')", "5"},
        {"juiLargest(values:/costs,field:'cents')", "12050"},
        {"juiLargest(values:/costs,field:'cents',where:'open')", "8000"},
        {"juiSmallest(values:/costs,field:'day')", "2026-11-30"},
        {"juiLargest(values:/costs,field:'day')", "2026-12-24"},
        {"juiSmallest(values:[7])", "7"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void a_list_with_a_gap_is_not_known(ctest_t *test) {
    static const Case cases[] = {
        {"juiSum(values:/gone,field:'cents')", "?"},
        {"juiCount(values:/gone)", "?"},
        {"juiCount(values:/income)", "?"},
        {"juiSmallest(values:/empty,field:'cents')", "?"},
        {"juiLargest(values:/costs,field:'cents',where:'state',is:'lost')", "?"},
        {"juiSum(values:/costs,field:'gone')", "?"},
        {"juiSum(values:/costs,field:/gone)", "?"},
        {"juiSum(values:/costs,field:'state')", "?"},
        {"juiSum(values:/costs)", "?"},
        {"juiCount(values:/costs,where:'gone')", "?"},
        {"juiCount(values:/costs,where:'state',is:/gone)", "?"},
        {"juiCount(values:/costs,where:/gone)", "?"},
        {"juiSum(values:[1,/gone])", "?"},
        {"juiSum(values:[/large,/large,1])", "?"},
        {"juiSmallest(values:[true])", "?"},
        {"juiSmallest(values:[1,'word'])", "?"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
    put_number("/costs/2/cents", 1, 0);
    put_number("/costs/4/cents", 1, 0);
    says(test, "juiSum(values:/costs,field:'cents')", "?");
    put_number("/costs/3/cents", 1, 0);
    says(test, "juiSum(values:/costs,field:'cents')", "20053");
    put_kind("/costs/3/cents", jui_kind_null);
    says(test, "juiSum(values:/costs,field:'cents')", "?");
    says(test, "juiCount(values:/costs)", "5");
}

#define NO_CHOICE "juiChoose(if:/gone,then:1,else:2)"
#define NO_BRANCH "juiChoose(if:false,then:1)"
#define NO_PICK "juiPick(value:'x',from:{a:1})"
#define NO_OTHER "juiKnown(value:/gone)"

static void what_was_left_out_is_not_known(ctest_t *test) {
    static const char *const values[] = {NO_CHOICE, NO_BRANCH, NO_PICK, NO_OTHER};
    static const char *const around[][2] = {
        {"juiMoney(currency:'EUR',value:", ")"}, {"juiNumber(value:", ")"}, {"formatNumber(value:", ")"}, {"formatMinorUnits(currency:'EUR',value:", ")"},
        {"juiAdd(b:1,a:", ")"}, {"juiEqual(b:0,a:", ")"}, {"juiSum(values:/costs,field:'cents',where:'state',is:", ")"},
        {"juiSum(values:/costs,field:'cents',is:5,where:", ")"}, {"juiSum(values:/costs,field:", ")"}, {"juiCount(values:/costs,where:'state',is:", ")"},
        {"juiCount(values:", ")"}, {"juiChoose(then:'yes',else:'no',if:", ")"}, {"juiPick(from:{a:1},otherwise:'other',value:", ")"}
    };
    static char line[256];
    for (uint32_t i = 0; i < sizeof values / sizeof values[0] * (sizeof around / sizeof around[0]); i++) {
        const char *const *outer = around[i / (sizeof values / sizeof values[0])];
        snprintf(line, sizeof line, "%s%s%s", outer[0], values[i % (sizeof values / sizeof values[0])], outer[1]);
        says(test, line, "?");
    }
    says(test, "juiKnown(value:juiMoney(value:" NO_CHOICE ",currency:'EUR'),otherwise:'nk')", "nk");
}

static void results_nest_and_format(ctest_t *test) {
    static const Case cases[] = {
        {"formatMinorUnits(value:juiSum(values:/costs,field:'cents'),currency:'EUR')", "\xe2\x82\xac" "200.55"},
        {"juiKnown(value:formatMinorUnits(value:juiSum(values:/gone),currency:'EUR'),otherwise:'not known')", "not known"},
        {"formatNumber(value:juiShare(part:juiSum(values:/costs,field:'cents'),whole:/income,decimals:1),decimals:1)", "33.4"},
        {"juiChoose(if:juiGreater(a:juiSum(values:/costs,field:'cents'),b:/income),then:'loss',else:'gain')", "gain"},
        {"and(values:[juiLess(a:1,b:2),juiEqual(a:'x',b:'x')])", "true"},
        {"and(values:[juiLess(a:1,b:2),juiLess(a:/gone,b:2)])", "false"},
        {"juiChoose(if:true,then:5,else:juiAdd(a:/gone,b:1))", "5"},
        {"juiChoose(if:required(value:null),then:'yes',else:'no')", "no"},
        {"juiChoose(if:required(value:0),then:'yes',else:'no')", "yes"},
        {"juiChoose(if:required(value:false),then:'yes',else:'no')", "yes"},
        {"juiKnown(value:formatMinorUnits(value:juiMultiply(a:juiAdd(a:juiSum(values:/costs,field:'cents'),b:juiSubtract(a:/income,"
         "b:juiDivide(a:5,b:2))),b:1),currency:'EUR'),otherwise:'?')", "\xe2\x82\xac" "800.52"},
        {"juiCount(values:[1,2],where:'gone')", "?"},
        {"juiSums(values:/costs)", "failed"},
        {"juisum(values:/costs)", "failed"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static void amounts_carry_the_sign_after_them(ctest_t *test) {
    static const Case cases[] = {
        {"juiMoney(value:431050,currency:'EUR')", "4,310.50\xc2\xa0\xe2\x82\xac"},
        {"juiMoney(value:-1200,currency:'EUR')", "\xe2\x88\x92" "12.00\xc2\xa0\xe2\x82\xac"},
        {"juiMoney(value:5,currency:'EUR')", "0.05\xc2\xa0\xe2\x82\xac"},
        {"juiMoney(value:1500,currency:'JPY')", "1,500\xc2\xa0\xc2\xa5"},
        {"juiMoney(value:-250,currency:'QQQ')", "\xe2\x88\x92" "2.50\xc2\xa0QQQ"},
        {"juiMoney(value:431050,currency:'EUR',grouping:false)", "4310.50\xc2\xa0\xe2\x82\xac"},
        {"juiMoney(value:null,currency:'EUR')", "?"},
        {"juiMoney(value:true,currency:'EUR')", "?"},
        {"juiMoney(currency:'EUR')", "?"},
        {"juiMoney(value:100,currency:/gone)", "?"},
        {"juiMoney(value:100,currency:null)", "?"},
        {"juiMoney(value:100,currency:'')", "?"},
        {"juiMoney(value:100,currency:978)", "?"},
        {"juiNumber(value:true)", "?"},
        {"juiNumber(value:7.5,decimals:2)", "7.50"},
        {"juiMoney(value:juiSum(values:/gone),currency:'EUR')", "?"},
        {"juiKnown(value:juiMoney(value:/gone,currency:'EUR'),otherwise:'not known')", "not known"},
        {"juiNumber(value:7.25)", "7.25"},
        {"juiNumber(value:7.50)", "7.5"},
        {"juiNumber(value:7)", "7"},
        {"juiNumber(value:-1234.5)", "\xe2\x88\x92" "1,234.5"},
        {"juiNumber(value:2.5,decimals:0)", "3"},
        {"juiNumber(value:/gone)", "?"},
        {"formatNumber(value:-7)", "-7"},
        {"formatMinorUnits(value:-1200,currency:'EUR')", "-\xe2\x82\xac" "12.00"},
    };
    all_say(test, cases, sizeof cases / sizeof cases[0]);
}

static int64_t next_random(uint64_t *state, uint32_t digits) {
    int64_t limit = 1;
    for (uint32_t i = 0; i < digits; i++) {
        limit *= 10;
    }
    *state = *state * 6364136223846793005u + 1442695040888963407u;
    return (int64_t)(*state >> 1) % limit;
}

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static int divides_well(int64_t left, int64_t right) {
    int64_t quotient = strtoll(said("juiDivide(a:/left,b:/right)"), NULL, 10);
    int64_t rest = left - quotient * right;
    int64_t twice = magnitude(rest) * 2;
    bool outward = magnitude(quotient * right) >= magnitude(left);
    return twice < magnitude(right) || (twice == magnitude(right) && outward);
}

static void many_numbers_hold_against_their_inverse(ctest_t *test) {
    uint64_t state = 20261229;
    costs();
    for (uint32_t i = 0; i < 4000; i++) {
        int64_t left = next_random(&state, 1 + i % 17);
        int64_t right = 1 + next_random(&state, 1 + i % 5);
        left = i % 2 == 0 ? left : -left;
        right = i % 3 == 0 ? -right : right;
        put_number("/left", left, 0);
        put_number("/right", right, 0);
        CHECK(test, divides_well(left, right));
        CHECK(test, strtoll(said("juiSubtract(a:juiAdd(a:/left,b:/right),b:/right)"), NULL, 10) == left);
        bool fits = magnitude(left) < 4611686018427387904 / magnitude(right);
        says(test, "juiEqual(a:juiDivide(a:juiMultiply(a:/left,b:/right),b:/right),b:/left)", fits ? "true" : "?");
    }
    CHECK(test, next_random(&state, 17) <= most_mantissa);
}

CTEST_SUITE("compute", { "whole_numbers_are_exact", whole_numbers_are_exact },
            { "a_quotient_rounds_once_half_away_from_zero", a_quotient_rounds_once_half_away_from_zero },
            { "what_is_not_known_stays_not_known", what_is_not_known_stays_not_known }, { "values_compare", values_compare },
            { "size_and_letters_do_not_mix", size_and_letters_do_not_mix },
            { "a_value_is_chosen", a_value_is_chosen }, { "a_list_is_counted_and_summed", a_list_is_counted_and_summed },
            { "a_list_with_a_gap_is_not_known", a_list_with_a_gap_is_not_known }, { "what_was_left_out_is_not_known", what_was_left_out_is_not_known },
            { "results_nest_and_format", results_nest_and_format },
            { "amounts_carry_the_sign_after_them", amounts_carry_the_sign_after_them },
            { "many_numbers_hold_against_their_inverse", many_numbers_hold_against_their_inverse })
