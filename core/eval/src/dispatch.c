#include "route.h"

static const char *const function_names[] = {
    "required", "regex",          "length",     "numeric", "email",   "formatString", "formatNumber",
    "formatCurrency", "formatMinorUnits", "formatDate", "pluralize", "openUrl", "and", "or", "not",
};

EvalFunction eval_function_of_raw(const uint8_t *bytes, uint32_t length) {
    return jui_bytes_among_raw(bytes, length, function_names, eval_function_count);
}

static JuiExprStatus checked(const EvalCall *call, EvalFunction function, JuiValue *result) {
    switch (function) {
    case eval_required: return eval_required_call(call, result);
    case eval_regex: return eval_regex_call(call, result);
    case eval_length: return eval_length_call(call, result);
    case eval_numeric: return eval_numeric_call(call, result);
    default: return eval_email_call(call, result);
    }
}

JuiExprStatus eval_dispatch(const EvalCall *call, EvalFunction function, JuiValue *result) {
    if (function <= eval_email) {
        return checked(call, function, result);
    }
    if (function >= eval_and) {
        return eval_logic(call, function, result);
    }
    switch (function) {
    case eval_format_number: return eval_format_number_call(call, result);
    case eval_format_currency: return eval_format_currency_call(call, result);
    case eval_format_minor_units: return eval_format_minor_units_call(call, result);
    case eval_format_date: return eval_format_date_call(call, result);
    case eval_pluralize: return eval_pluralize_call(call, result);
    case eval_open_url: return eval_open_url_call(call, result);
    default: return eval_format_text(call, result);
    }
}
