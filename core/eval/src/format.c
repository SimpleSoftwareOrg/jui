#include <stddef.h>

#include "internal.h"

enum {
    default_decimals = 3,
    currency_decimals = 2,
    plural_two = 2,
    case_bit = 0x20,
    control_last = 0x20
};

typedef struct {
    const char *code;
    const char *symbol;
} Currency;

static const Currency currencies[] = {
    {"USD", "$"},   {"EUR", "\xe2\x82\xac"}, {"GBP", "\xc2\xa3"},     {"JPY", "\xc2\xa5"}, {"CAD", "CA$"},
    {"AUD", "A$"},  {"CNY", "CN\xc2\xa5"},   {"INR", "\xe2\x82\xb9"}, {"KRW", "\xe2\x82\xa9"}, {"BRL", "R$"},
    {"MXN", "MX$"}, {"HKD", "HK$"},          {"NZD", "NZ$"},          {"TWD", "NT$"},      {"ILS", "\xe2\x82\xaa"},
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

static JuiExprStatus decimals_failed(void) {
    JuiBytes none = {0, 0};
    return eval_fail("decimals must be a number", none);
}

static JuiExprStatus formatted(const EvalCall *call, JuiNumber number, JuiNumberStyle style) {
    JuiBytes text = {0, 0};
    JuiExprStatus status = jui_expr_format(call->expr, number, style, &text);
    JuiBytes none = {0, 0};
    return status == jui_expr_type_error ? eval_fail("decimals out of range", none) : status;
}

JuiExprStatus eval_format_number_call(const EvalCall *call, JuiValue *result) {
    JuiNumber number = {0, 0};
    JuiNumberStyle style = {default_decimals, eval_grouping(call), true};
    uint32_t start = call->expr->scratch_used;
    *result = eval_string("");
    if (!eval_amount(call, &number)) {
        return jui_expr_ok;
    }
    bool given = !eval_missing(eval_argument(call, "decimals"));
    if (!eval_decimals(call, default_decimals, &style.decimals)) {
        return decimals_failed();
    }
    style.trim = !given;
    JuiExprStatus status = formatted(call, number, style);
    *result = eval_since(call->expr, start);
    return status;
}

static const char *symbol_of(JuiBytes code) {
    for (uint32_t i = 0; i < sizeof currencies / sizeof currencies[0]; i++) {
        if (eval_same(code, currencies[i].code)) {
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

JuiExprStatus eval_format_currency_call(const EvalCall *call, JuiValue *result) {
    JuiNumber number = {0, 0};
    JuiNumberStyle style = {currency_decimals, eval_grouping(call), false};
    *result = eval_string("");
    if (!eval_amount(call, &number) || number.mantissa == INT64_MIN) {
        return jui_expr_ok;
    }
    if (!eval_decimals(call, currency_decimals, &style.decimals)) {
        return decimals_failed();
    }
    uint32_t start = call->expr->scratch_used;
    bool negative = number.mantissa < 0;
    number.mantissa = negative ? -number.mantissa : number.mantissa;
    if ((negative && !eval_put_text(call->expr, "-")) || !put_symbol(call, eval_argument(call, "currency"))) {
        return jui_expr_full;
    }
    JuiExprStatus status = formatted(call, number, style);
    *result = eval_since(call->expr, start);
    return status;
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

static bool letter(uint8_t byte) {
    uint8_t lower = byte | case_bit;
    return lower >= 'a' && lower <= 'z';
}

static bool scheme_byte(uint8_t byte) {
    return letter(byte) || (byte >= '0' && byte <= '9') || byte == '+' || byte == '-' || byte == '.';
}

static uint32_t scheme_end(JuiBytes url, uint32_t start) {
    uint32_t spot = start;
    bool first = spot < url.length && letter(url.bytes[spot]);
    while (first && spot < url.length && url.bytes[spot] != ':') {
        first = scheme_byte(url.bytes[spot]);
        spot++;
    }
    return first && spot < url.length ? spot : start;
}

static bool folded_same(JuiBytes text, const char *word) {
    uint32_t length = 0;
    bool same = true;
    for (uint32_t i = 0; same && i < text.length; i++) {
        same = word[i] != 0 && (text.bytes[i] | case_bit) == (uint8_t)word[i];
        length = i + 1;
    }
    return same && word[length] == 0;
}

static bool allowed_scheme(JuiBytes scheme) {
    return folded_same(scheme, "https");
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
    uint32_t start = 0;
    *result = eval_blank(jui_type_null);
    while (url.type == jui_type_string && start < url.text.length && url.text.bytes[start] <= control_last) {
        start++;
    }
    if (url.type != jui_type_string || start == url.text.length) {
        return jui_expr_ok;
    }
    uint32_t end = scheme_end(url.text, start);
    JuiBytes scheme = {url.text.bytes + start, end - start};
    if (scheme.length == 0 || !allowed_scheme(scheme)) {
        return open_url_error(call, "Unsupported URL scheme: ", scheme);
    }
    if (call->route != NULL) {
        route_open_ready(call->route->routing, call->route->surface, url.text);
    }
    return jui_expr_ok;
}

JuiExprStatus eval_format_text(const EvalCall *call, JuiValue *result) {
    return text_result(call, eval_argument(call, "value"), result);
}
