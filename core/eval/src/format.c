#include <stddef.h>

#include "internal.h"

enum {
    default_decimals = 3,
    currency_decimals = 2,
    three_decimals = 3,
    first_with_three = 17,
    decimal_base = 10,
    plural_two = 2,
    case_bit = 0x20
};

typedef struct {
    const char *code;
    const char *symbol;
} Currency;

typedef struct {
    uint32_t decimals;
    uint32_t minor;
    bool currency;
} AmountForm;

static const Currency currencies[] = {
    {"USD", "$"},   {"EUR", "\xe2\x82\xac"}, {"GBP", "\xc2\xa3"},     {"JPY", "\xc2\xa5"}, {"CAD", "CA$"},
    {"AUD", "A$"},  {"CNY", "CN\xc2\xa5"},   {"INR", "\xe2\x82\xb9"}, {"KRW", "\xe2\x82\xa9"}, {"BRL", "R$"},
    {"MXN", "MX$"}, {"HKD", "HK$"},          {"NZD", "NZ$"},          {"TWD", "NT$"},      {"ILS", "\xe2\x82\xaa"},
};

static const char uncommon_codes[][sizeof "jpy"] = {
    "jpy", "krw", "vnd", "clp", "isk", "ugx", "xaf", "xof", "bif", "djf", "gnf", "kmf", "pyg", "rwf",
    "uyi", "vuv", "xpf", "bhd", "kwd", "omr", "jod", "tnd", "iqd", "lyd",
};

static const uint8_t no_break_space[] = "\xc2\xa0";
static const char *const plural_names[] = {"zero", "one", "two"};

static JuiExprStatus text_result(const EvalCall *call, JuiValue value, JuiValue *result) {
    JuiBytes text = {0, 0};
    if (!eval_text(call, value, &text)) {
        return jui_expr_full;
    }
    *result = eval_blank(jui_type_string);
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
    for (uint32_t i = 0; i < sizeof currencies / sizeof currencies[0]; i++) {
        if (jui_bytes_is(code, currencies[i].code)) {
            return currencies[i].symbol;
        }
    }
    return 0;
}

static bool put_symbol(const EvalCall *call, JuiValue currency) {
    JuiBytes code = {(const uint8_t *)"USD", sizeof "USD" - 1};
    if (!eval_missing(currency) && !eval_text(call, currency, &code)) {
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
    return (!negative || eval_put_text(call->expr, "-")) && put_symbol(call, eval_argument(call, "currency"));
}

static void move_point(JuiNumber *number, uint32_t places) {
    number->scale += places;
    while (number->scale > jui_data_scale_cap) {
        number->mantissa /= decimal_base;
        number->scale--;
    }
}

static JuiExprStatus format_amount(const EvalCall *call, AmountForm form, JuiValue *result) {
    JuiNumber number = {0, 0};
    JuiNumberStyle style = {form.decimals, eval_grouping(call), !form.currency && eval_missing(eval_argument(call, "decimals"))};
    JuiBytes text = {0, 0};
    *result = eval_string("");
    if (!eval_amount(call, &number) || (form.currency && number.mantissa == INT64_MIN)) {
        return jui_expr_ok;
    }
    move_point(&number, form.minor);
    if (!eval_decimals(call, form.decimals, &style.decimals)) {
        return eval_fail("decimals must be a number", text);
    }
    uint32_t start = call->expr->scratch_used;
    if (form.currency && !put_currency(call, &number)) {
        return jui_expr_full;
    }
    JuiExprStatus status = jui_expr_format(call->expr, number, style, &text);
    *result = eval_since(call->expr, start);
    return status == jui_expr_type_error ? eval_fail("decimals out of range", (JuiBytes){0, 0}) : status;
}

JuiExprStatus eval_format_number_call(const EvalCall *call, JuiValue *result) {
    return format_amount(call, (AmountForm){default_decimals, 0, false}, result);
}

JuiExprStatus eval_format_currency_call(const EvalCall *call, JuiValue *result) {
    return format_amount(call, (AmountForm){currency_decimals, 0, true}, result);
}

static uint32_t minor_digits(JuiBytes code) {
    for (uint32_t i = 0; i < sizeof uncommon_codes / sizeof uncommon_codes[0]; i++) {
        if (eval_same_folded(code, uncommon_codes[i])) {
            return i < first_with_three ? 0 : three_decimals;
        }
    }
    return currency_decimals;
}

JuiExprStatus eval_format_minor_units_call(const EvalCall *call, JuiValue *result) {
    JuiValue currency = eval_argument(call, "currency");
    JuiBytes code = {0, 0};
    if (!eval_missing(currency) && !eval_text(call, currency, &code)) {
        return jui_expr_full;
    }
    uint32_t digits = minor_digits(code);
    return format_amount(call, (AmountForm){digits, digits, true}, result);
}

static uint32_t plural_category(const EvalCall *call) {
    JuiNumber number = {0, 0};
    JuiValue value = eval_argument(call, "value");
    bool known = value.type == jui_type_absent || eval_number(value, &number);
    double amount = jui_number_to_double(number);
    for (uint32_t i = 0; known && i < sizeof plural_names / sizeof plural_names[0]; i++) {
        double wanted = i;
        if (amount == wanted && eval_argument(call, plural_names[i]).type != jui_type_absent) {
            return i;
        }
    }
    return plural_two + 1;
}

JuiExprStatus eval_pluralize_call(const EvalCall *call, JuiValue *result) {
    uint32_t category = plural_category(call);
    JuiValue chosen = category <= plural_two ? eval_argument(call, plural_names[category]) : eval_blank(jui_type_absent);
    chosen = eval_missing(chosen) ? eval_argument(call, "other") : chosen;
    return text_result(call, chosen, result);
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
    JuiValue url = eval_argument(call, "url");
    *result = eval_blank(jui_type_null);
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
    return text_result(call, eval_argument(call, "value"), result);
}
