#ifndef JUI_CORE_EXPR_SRC_FORMAT_H
#define JUI_CORE_EXPR_SRC_FORMAT_H

#include "core/expr/expr.h"

enum {
    function_concat = 0
};

typedef struct {
    uint32_t decimals;
    bool grouping;
    bool trim;
} NumberStyle;

JuiExprStatus format_number(JuiExpr *expr, JuiNumber number, NumberStyle style, JuiBytes *text);
JuiExprStatus functions_apply(JuiExpr *expr, const JuiExprFrame *frame, JuiValue *result);
bool scratch_put(JuiExpr *expr, const uint8_t *bytes, uint32_t length);

#endif
