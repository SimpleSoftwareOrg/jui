#ifndef JUI_CORE_EVAL_EVAL_H
#define JUI_CORE_EVAL_EVAL_H

#include "core/expr/expr.h"

JuiExprStatus jui_eval(JuiExpr *expr, JuiExprInput input, JuiValue *result);
bool jui_eval_boolean(const JuiExpr *expr, const JuiData *data, JuiValue value);
JuiBytes jui_eval_reason(void);

#endif
