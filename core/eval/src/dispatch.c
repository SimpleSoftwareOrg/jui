#include "route.h"

static const char function_names[] =
    "required\0regex\0length\0numeric\0email\0formatString\0formatNumber\0"
    "formatCurrency\0formatMinorUnits\0formatDate\0pluralize\0openUrl\0and\0or\0not\0"
    "juiAdd\0juiSubtract\0juiMultiply\0juiDivide\0juiShare\0juiEqual\0juiLess\0juiGreater\0juiAtLeast\0"
    "juiAtMost\0juiSum\0juiCount\0juiSmallest\0juiLargest\0juiChoose\0juiPick\0juiKnown\0juiMoney\0juiNumber\0";

EvalFunction eval_function_of_raw(const uint8_t *bytes, uint32_t length) {
    const char *word = function_names;
    uint32_t place = 0;
    while (place < eval_function_count && !jui_bytes_is_raw(bytes, length, word)) {
        while (*word != 0) {
            word++;
        }
        word++;
        place++;
    }
    return place;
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

static JuiExprStatus written(const EvalCall *call, EvalFunction function, JuiValue *result) {
    switch (function) {
    case eval_money: return eval_format_currency_call(call, true, true, result);
    case eval_plain_number: return eval_format_number_call(call, true, result);
    case eval_format_number: return eval_format_number_call(call, false, result);
    case eval_format_currency: return eval_format_currency_call(call, false, false, result);
    case eval_format_minor_units: return eval_format_currency_call(call, true, false, result);
    case eval_format_date: return eval_format_date_call(call, result);
    case eval_pluralize: return eval_pluralize_call(call, result);
    case eval_open_url: return eval_open_url_call(call, result);
    default: return eval_format_text(call, result);
    }
}

JuiExprStatus eval_dispatch(const EvalCall *call, EvalFunction function, JuiValue *result) {
    if (function <= eval_email) {
        return checked(call, function, result);
    }
    if (function < eval_and || function == eval_money || function == eval_plain_number) {
        return written(call, function, result);
    }
    return function > eval_not ? eval_compute(call, function, result) : eval_logic(call, function, result);
}
