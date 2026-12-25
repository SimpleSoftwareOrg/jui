#ifndef JUI_CORE_EXPR_SRC_FORMAT_H
#define JUI_CORE_EXPR_SRC_FORMAT_H

#include "core/expr/expr.h"

typedef struct {
    uint32_t decimals;
    bool grouping;
    bool trim;
} NumberStyle;

JuiExprStatus format_number(JuiExpr *expr, JuiNumber number, NumberStyle style, JuiBytes *text);
bool scratch_put(JuiExpr *expr, const uint8_t *bytes, uint32_t length);
void value_blank(JuiType type, JuiValue *value);
void value_of_node(const JuiData *data, uint32_t node, JuiValue *value);
JuiExprStatus functions_concat(JuiExpr *expr, const JuiData *data, uint32_t count, JuiValue *result);
int64_t jui_expr_rounded(int64_t mantissa, uint32_t scale);

#endif
