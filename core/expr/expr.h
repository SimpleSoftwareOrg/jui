#ifndef JUI_CORE_EXPR_EXPR_H
#define JUI_CORE_EXPR_EXPR_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"

enum {
    jui_expr_depth_cap = 100,
    jui_expr_stack_cap = 128,
    jui_expr_scratch_bytes = 2048,
    jui_expr_default_decimals = 3
};

typedef enum {
    jui_op_absent = 1,
    jui_op_null = 2,
    jui_op_true = 3,
    jui_op_false = 4,
    jui_op_number = 5,
    jui_op_string = 6,
    jui_op_path = 7,
    jui_op_call = 8,
    jui_op_concat = 9
} JuiOp;

typedef enum {
    jui_function_format_string = 1,
    jui_function_format_number = 2,
    jui_function_required = 3,
    jui_function_count = 4
} JuiFunction;

typedef enum {
    jui_expr_ok,
    jui_expr_recursion_limit,
    jui_expr_invalid,
    jui_expr_type_error,
    jui_expr_full
} JuiExprStatus;

typedef enum {
    jui_type_absent,
    jui_type_null,
    jui_type_bool,
    jui_type_number,
    jui_type_string,
    jui_type_node
} JuiType;

typedef struct {
    JuiType type;
    bool flag;
    JuiNumber number;
    JuiBytes text;
    uint32_t node;
} JuiValue;

typedef struct {
    uint32_t function;
    uint32_t arguments;
    uint32_t base;
} JuiExprFrame;

typedef struct {
    JuiValue stack[jui_expr_stack_cap];
    JuiExprFrame frames[jui_expr_depth_cap];
    uint8_t scratch[jui_expr_scratch_bytes];
    uint32_t stack_used;
    uint32_t depth;
    uint32_t scratch_used;
} JuiExpr;

typedef struct {
    JuiBytes code;
    const JuiData *data;
    uint32_t context;
} JuiExprInput;

JuiExprStatus jui_expr_eval(JuiExpr *expr, JuiExprInput input, JuiValue *result);
JuiExprStatus jui_expr_text(JuiExpr *expr, JuiValue value, JuiBytes *text);
int32_t jui_expr_integer(JuiValue value);
bool jui_expr_truthy(JuiValue value);
bool jui_expr_next_path(JuiBytes code, uint32_t *offset, JuiBytes *path);

#endif
