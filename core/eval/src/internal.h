#ifndef JUI_CORE_EVAL_SRC_INTERNAL_H
#define JUI_CORE_EVAL_SRC_INTERNAL_H

#include "core/eval/eval.h"

typedef struct {
    JuiExpr *expr;
    const JuiData *data;
    JuiValue arguments;
    const JuiRoute *route;
} EvalCall;

typedef struct {
    JuiBytes text;
    uint32_t spot;
    bool fine;
} EvalScan;

typedef enum {
    eval_required,
    eval_regex,
    eval_length,
    eval_numeric,
    eval_email,
    eval_format_string,
    eval_format_number,
    eval_format_currency,
    eval_format_minor_units,
    eval_format_date,
    eval_pluralize,
    eval_open_url,
    eval_and,
    eval_or,
    eval_not,
    eval_add,
    eval_subtract,
    eval_multiply,
    eval_divide,
    eval_share,
    eval_equal,
    eval_less,
    eval_greater,
    eval_at_least,
    eval_at_most,
    eval_sum,
    eval_count,
    eval_smallest,
    eval_largest,
    eval_join,
    eval_choose,
    eval_pick,
    eval_known,
    eval_money,
    eval_plain_number,
    eval_between,
    eval_function_count
} EvalFunction;

typedef struct {
    const char *key;
    JuiValue value;
} EvalMember;

void eval_argument(const EvalCall *call, const char *key, JuiValue *value);
void eval_blank(JuiType type, JuiValue *value);
void eval_flag(bool flag, JuiValue *value);
bool eval_missing_raw(const JuiValue *value);
bool eval_listed_raw(const EvalCall *call, const JuiValue *value);
JuiExprStatus eval_object(const EvalCall *call, const EvalMember *members, uint32_t count, JuiValue *result);
JuiExprStatus eval_extend(const EvalCall *call, JuiValue *object, const char *key, const char *text);
JuiExprStatus eval_validity(const EvalCall *call, bool valid, JuiValue *result);
void eval_string(const char *text, JuiValue *value);
bool eval_put(JuiExpr *expr, const uint8_t *bytes, uint32_t length);
bool eval_put_text(JuiExpr *expr, const char *text);
void eval_since(const JuiExpr *expr, uint32_t start, JuiValue *value);
bool eval_text_raw(const EvalCall *call, const JuiValue *value, JuiBytes *text);
bool eval_number_raw(const JuiValue *value, JuiNumber *number);
bool eval_parse_number_raw(const uint8_t *bytes, uint32_t length, JuiNumber *number);
JuiExprStatus eval_fail_raw(const char *reason, const uint8_t *bytes, uint32_t length);

bool eval_bounds_hold(const EvalCall *call, double number);
bool eval_decimals(const EvalCall *call, uint32_t fallback, uint32_t *decimals);
bool eval_grouping(const EvalCall *call);
bool eval_amount(const EvalCall *call, JuiNumber *number);
JuiExprStatus eval_required_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_regex_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_length_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_numeric_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_email_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_logic(const EvalCall *call, EvalFunction function, JuiValue *result);
void eval_between_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_compute(const EvalCall *call, EvalFunction function, JuiValue *result);
JuiExprStatus eval_format_number_call(const EvalCall *call, bool typeset, JuiValue *result);
JuiExprStatus eval_format_currency_call(const EvalCall *call, bool minor, bool typeset, JuiValue *result);
JuiExprStatus eval_pluralize_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_open_url_call(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_format_text(const EvalCall *call, JuiValue *result);
JuiExprStatus eval_format_date_call(const EvalCall *call, JuiValue *result);
bool eval_email_valid_raw(const uint8_t *bytes, uint32_t length);
bool eval_url_openable_raw(const uint8_t *bytes, uint32_t length);
void route_open_ready_raw(JuiRouting *routing, const uint8_t *bytes, uint32_t length);
void route_open_refused_raw(JuiRouting *routing, uint32_t surface, const uint8_t *bytes, uint32_t length);
bool eval_letter(uint8_t byte);
bool eval_alphanumeric(uint8_t byte);
bool eval_same_folded_raw(const uint8_t *bytes, uint32_t length, const char *word);
uint32_t eval_folded_among(JuiBytes text, const char *words, uint32_t width, uint32_t count);
bool eval_scan_digit(const EvalScan *scan);
int32_t eval_scan_number(EvalScan *scan, uint32_t digits);
bool eval_scan_take(EvalScan *scan, uint8_t byte);
bool eval_put_number(JuiExpr *expr, int32_t value, uint32_t width);

static inline bool eval_missing(JuiValue value) {
    return eval_missing_raw(&value);
}

static inline bool eval_listed(const EvalCall *call, JuiValue value) {
    return eval_listed_raw(call, &value);
}

static inline bool eval_text(const EvalCall *call, JuiValue value, JuiBytes *text) {
    return eval_text_raw(call, &value, text);
}

static inline bool eval_number(JuiValue value, JuiNumber *number) {
    return eval_number_raw(&value, number);
}

static inline bool eval_parse_number(JuiBytes text, JuiNumber *number) {
    return eval_parse_number_raw(text.bytes, text.length, number);
}

static inline JuiExprStatus eval_fail(const char *reason, JuiBytes detail) {
    return eval_fail_raw(reason, detail.bytes, detail.length);
}

static inline bool eval_same_folded(JuiBytes text, const char *word) {
    return eval_same_folded_raw(text.bytes, text.length, word);
}

static inline bool eval_email_valid(JuiBytes text) {
    return eval_email_valid_raw(text.bytes, text.length);
}

static inline bool eval_url_openable(JuiBytes url) {
    return eval_url_openable_raw(url.bytes, url.length);
}

static inline void route_open_ready(JuiRouting *routing, JuiBytes url) {
    route_open_ready_raw(routing, url.bytes, url.length);
}

static inline void route_open_refused(JuiRouting *routing, uint32_t surface, JuiBytes message) {
    route_open_refused_raw(routing, surface, message.bytes, message.length);
}

#endif
