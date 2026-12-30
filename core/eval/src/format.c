#include <stddef.h>

#include "internal.h"

enum {
    default_decimals = 3,
    currency_decimals = 2,
    three_decimals = 3,
    first_with_three = 17,
    decimal_base = 10,
    plural_other = 3,
    case_bit = 0x20
};

typedef struct {
    uint32_t decimals;
    uint32_t minor;
    bool currency;
    bool typeset;
} AmountForm;

enum { currency_count = 15 };

static const char currency_codes[] =
    "usd\0eur\0gbp\0jpy\0cad\0aud\0cny\0inr\0krw\0brl\0mxn\0hkd\0nzd\0twd\0ils\0";

static const char currency_symbols[] =
    "$\0\xe2\x82\xac\0\xc2\xa3\0\xc2\xa5\0CA$\0A$\0CN\xc2\xa5\0\xe2\x82\xb9\0\xe2\x82\xa9\0R$\0MX$\0HK$\0NZ$\0NT$\0\xe2\x82\xaa\0";

enum { code_width = 4, uncommon_count = 24 };

static const char uncommon_codes[] =
    "jpy\0krw\0vnd\0clp\0isk\0ugx\0xaf\0xof\0bif\0djf\0gnf\0kmf\0"
    "pyg\0rwf\0uyi\0vuv\0xpf\0bhd\0kwd\0omr\0jod\0tnd\0iqd\0lyd\0";

static const uint8_t no_break_space[] = "\xc2\xa0";
static const char *const plural_names[] = {"zero", "one", "two", "other"};

static JuiExprStatus text_result(const EvalCall *call, const JuiValue *value, JuiValue *result) {
    JuiBytes text = {0, 0};
    if (!eval_text_raw(call, value, &text)) {
        return jui_expr_full;
    }
    eval_blank(jui_type_string, result);
    result->text = text;
    return jui_expr_ok;
}

static void upper_since(JuiExpr *expr, uint32_t start) {
    for (uint32_t i = start; i < expr->scratch_used; i++) {
        bool lower = expr->scratch[i] >= 'a' && expr->scratch[i] <= 'z';
        expr->scratch[i] = lower ? expr->scratch[i] ^ case_bit : expr->scratch[i];
    }
}

static const char *symbol_of(JuiBytes code) {
    uint32_t place = eval_folded_among(code, currency_codes, code_width, currency_count);
    if (place >= currency_count) {
        return 0;
    }
    const char *symbol = currency_symbols;
    for (uint32_t i = 0; i < place; i++) {
        while (*symbol != '\0') {
            symbol++;
        }
        symbol++;
    }
    return symbol;
}

__attribute__((noinline)) static bool put_symbol(const EvalCall *call, const JuiValue *currency) {
    JuiBytes code = {(const uint8_t *)"USD", sizeof "USD" - 1};
    if (!eval_missing_raw(currency) && !eval_text_raw(call, currency, &code)) {
        return false;
    }
    uint32_t start = call->expr->scratch_used;
    bool fine = eval_put(call->expr, code.bytes, code.length);
    upper_since(call->expr, start);
    JuiBytes upper = {call->expr->scratch + start, call->expr->scratch_used - start};
    const char *symbol = fine ? symbol_of(upper) : 0;
    call->expr->scratch_used = symbol != 0 ? start : call->expr->scratch_used;
    return symbol != 0 ? eval_put_text(call->expr, symbol) : fine && eval_put(call->expr, no_break_space, sizeof no_break_space - 1);
}

static bool put_currency(const EvalCall *call, JuiNumber *number) {
    bool negative = number->mantissa < 0;
    number->mantissa = negative ? -number->mantissa : number->mantissa;
    JuiValue currency;
    eval_argument(call, "currency", &currency);
    return (!negative || eval_put_text(call->expr, "-")) && put_symbol(call, &currency);
}

static bool put_unit(const EvalCall *call) {
    JuiExpr *expr = call->expr;
    JuiValue currency;
    eval_argument(call, "currency", &currency);
    bool fine = eval_put(expr, no_break_space, sizeof no_break_space - 1) && put_symbol(call, &currency);
    expr->scratch_used -= fine && expr->scratch[expr->scratch_used - 1] == no_break_space[1] ? sizeof no_break_space - 1 : 0;
    return fine;
}

static void move_point(JuiNumber *number, uint32_t places) {
    number->scale += places;
    while (number->scale > jui_data_scale_cap) {
        number->mantissa /= decimal_base;
        number->scale--;
    }
}

static bool decimals_given(const EvalCall *call) {
    JuiValue decimals;
    eval_argument(call, "decimals", &decimals);
    return !eval_missing_raw(&decimals);
}

static bool put_after(const EvalCall *call, bool wanted) {
    return !wanted || put_unit(call);
}

static JuiExprStatus emit_amount(const EvalCall *call, AmountForm form, JuiNumber number, JuiValue *result) {
    JuiNumberStyle style = {form.decimals, eval_grouping(call), !form.currency && !decimals_given(call), form.typeset};
    if (!eval_decimals(call, form.decimals, &style.decimals)) {
        return eval_fail("decimals must be a number", (JuiBytes){0, 0});
    }
    uint32_t start = call->expr->scratch_used;
    bool leads = form.currency && !form.typeset;
    if (leads && !put_currency(call, &number)) {
        return jui_expr_full;
    }
    JuiBytes text = {0, 0};
    JuiExprStatus status = jui_expr_format(call->expr, number, style, &text);
    if (status == jui_expr_ok && !put_after(call, form.currency && !leads)) {
        return jui_expr_full;
    }
    eval_since(call->expr, start, result);
    return status == jui_expr_type_error ? eval_fail("decimals out of range", (JuiBytes){0, 0}) : status;
}

static JuiExprStatus format_amount(const EvalCall *call, AmountForm form, JuiValue *result) {
    JuiNumber number = {0, 0};
    eval_string("", result);
    if (!eval_amount(call, form.typeset, &number) || (form.currency && number.mantissa == INT64_MIN)) {
        return jui_expr_ok;
    }
    move_point(&number, form.minor);
    return emit_amount(call, form, number, result);
}

JuiExprStatus eval_format_number_call(const EvalCall *call, bool typeset, JuiValue *result) {
    return format_amount(call, (AmountForm){default_decimals, 0, false, typeset}, result);
}

static uint32_t minor_digits(JuiBytes code) {
    uint32_t place = eval_folded_among(code, uncommon_codes, code_width, uncommon_count);
    if (place == uncommon_count) {
        return currency_decimals;
    }
    return place < first_with_three ? 0 : three_decimals;
}

JuiExprStatus eval_format_currency_call(const EvalCall *call, bool minor, bool typeset, JuiValue *result) {
    JuiValue currency;
    eval_argument(call, "currency", &currency);
    JuiBytes code = {0, 0};
    if (!eval_missing_raw(&currency) && !eval_text_raw(call, &currency, &code)) {
        return jui_expr_full;
    }
    if (typeset && (currency.type != jui_type_string || code.length == 0)) {
        eval_string("", result);
        return jui_expr_ok;
    }
    uint32_t digits = minor_digits(code);
    return format_amount(call, (AmountForm){digits, minor ? digits : 0, true, typeset}, result);
}

static uint32_t plural_category(const EvalCall *call) {
    JuiNumber number = {0, 0};
    JuiValue value;
    eval_argument(call, "value", &value);
    bool known = value.type == jui_type_absent || eval_number_raw(&value, &number);
    double amount = jui_number_to_double(number);
    uint32_t category = known ? 0 : plural_other;
    while (category < plural_other && amount != category) {
        category++;
    }
    return category;
}

JuiExprStatus eval_pluralize_call(const EvalCall *call, JuiValue *result) {
    JuiValue chosen;
    eval_argument(call, plural_names[plural_category(call)], &chosen);
    if (eval_missing_raw(&chosen)) {
        eval_argument(call, plural_names[plural_other], &chosen);
    }
    return text_result(call, &chosen, result);
}

static bool scheme_byte(uint8_t byte) {
    return eval_alphanumeric(byte) || byte == '+' || byte == '-' || byte == '.';
}

static uint32_t scheme_end(JuiBytes url, uint32_t start) {
    uint32_t spot = start;
    bool first = spot < url.length && eval_letter(url.bytes[spot]);
    while (first && spot < url.length && url.bytes[spot] != ':') {
        first = scheme_byte(url.bytes[spot]);
        spot++;
    }
    return first && spot < url.length ? spot : start;
}

static bool allowed_scheme(JuiBytes scheme) {
    return eval_same_folded(scheme, "https");
}

static JuiExprStatus open_url_error(const EvalCall *call, const char *message, JuiBytes detail) {
    JuiExprStatus status = eval_fail(message, detail);
    if (call->route != NULL) {
        route_open_refused(call->route->routing, call->route->surface, jui_eval_reason());
    }
    return status;
}

JuiExprStatus eval_open_url_call(const EvalCall *call, JuiValue *result) {
    JuiValue url;
    eval_argument(call, "url", &url);
    eval_blank(jui_type_null, result);
    if (url.type != jui_type_string) {
        return jui_expr_ok;
    }
    if (!eval_url_openable(url.text)) {
        JuiBytes scheme = {url.text.bytes, scheme_end(url.text, 0)};
        bool other = scheme.length > 0 && !allowed_scheme(scheme);
        const char *message = other ? "Unsupported URL scheme: " : "Refused URL";
        return open_url_error(call, message, other ? scheme : (JuiBytes){0, 0});
    }
    if (call->route != NULL) {
        route_open_ready(call->route->routing, url.text);
    }
    return jui_expr_ok;
}

JuiExprStatus eval_format_text(const EvalCall *call, JuiValue *result) {
    JuiValue value;
    eval_argument(call, "value", &value);
    return text_result(call, &value, result);
}
