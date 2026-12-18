#include <string.h>

#include "format.h"

enum {
    word_bytes = sizeof(uint32_t),
    mantissa_bytes = sizeof(int64_t),
    integer_limit = INT32_MAX,
    half_base = jui_number_base / 2,
    call_operand_bytes = 2
};

typedef struct {
    JuiBytes code;
    uint32_t offset;
    bool bad;
} Cursor;

static JuiBytes take_span(Cursor *cursor, uint32_t length) {
    JuiBytes span = {0, 0};
    if (length > cursor->code.length - cursor->offset) {
        cursor->bad = true;
        return span;
    }
    span.bytes = cursor->code.bytes + cursor->offset;
    span.length = length;
    cursor->offset += length;
    return span;
}

static uint32_t take_byte(Cursor *cursor) {
    JuiBytes span = take_span(cursor, 1);
    return span.length == 1 ? span.bytes[0] : 0;
}

static uint32_t take_word(Cursor *cursor) {
    uint32_t word = 0;
    JuiBytes span = take_span(cursor, word_bytes);
    if (span.length == word_bytes) {
        memcpy(&word, span.bytes, word_bytes);
    }
    return word;
}

static JuiValue blank(JuiType type) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = type;
    value.node = jui_data_none;
    return value;
}

static JuiValue take_number(Cursor *cursor) {
    JuiValue value = blank(jui_type_number);
    JuiBytes span = take_span(cursor, mantissa_bytes);
    value.number.scale = take_byte(cursor);
    if (span.length == mantissa_bytes) {
        memcpy(&value.number.mantissa, span.bytes, mantissa_bytes);
    }
    cursor->bad = cursor->bad || value.number.scale > jui_data_scale_cap;
    return value;
}

static JuiValue node_value(const JuiData *data, uint32_t node) {
    JuiKind kind = jui_data_kind(data, node);
    JuiValue value = blank(jui_type_absent);
    value.node = node;
    if (kind == jui_kind_null) {
        value.type = jui_type_null;
    } else if (kind == jui_kind_bool) {
        value.type = jui_type_bool;
        value.flag = jui_data_flag(data, node);
    } else if (kind == jui_kind_number) {
        value.type = jui_type_number;
        value.number = jui_data_number(data, node);
    } else if (kind == jui_kind_string) {
        value.type = jui_type_string;
        value.text = jui_data_text(data, node);
    } else if (kind != jui_kind_absent) {
        value.type = jui_type_node;
    }
    return value;
}

static JuiExprStatus push(JuiExpr *expr, JuiValue value) {
    if (expr->stack_used >= jui_expr_stack_cap) {
        return jui_expr_full;
    }
    expr->stack[expr->stack_used] = value;
    expr->stack_used++;
    return jui_expr_ok;
}

static JuiExprStatus settle(JuiExpr *expr) {
    while (expr->depth > 0) {
        const JuiExprFrame *frame = &expr->frames[expr->depth - 1];
        if (expr->stack_used - frame->base < frame->arguments) {
            return jui_expr_ok;
        }
        JuiValue result = blank(jui_type_absent);
        JuiExprStatus status = functions_apply(expr, frame, &result);
        if (status != jui_expr_ok) {
            return status;
        }
        expr->stack_used = frame->base;
        expr->depth--;
        status = push(expr, result);
        if (status != jui_expr_ok) {
            return status;
        }
    }
    return jui_expr_ok;
}

static JuiExprStatus open_frame(JuiExpr *expr, uint32_t function, uint32_t arguments) {
    if (expr->depth >= jui_expr_depth_cap) {
        return jui_expr_recursion_limit;
    }
    JuiExprFrame *frame = &expr->frames[expr->depth];
    frame->function = function;
    frame->arguments = arguments;
    frame->base = expr->stack_used;
    expr->depth++;
    return settle(expr);
}

static JuiValue literal(uint32_t opcode, Cursor *cursor, const JuiExprInput *input) {
    JuiValue value = blank(jui_type_absent);
    if (opcode == jui_op_null || opcode == jui_op_true || opcode == jui_op_false) {
        value.type = opcode == jui_op_null ? jui_type_null : jui_type_bool;
        value.flag = opcode == jui_op_true;
    } else if (opcode == jui_op_number) {
        value = take_number(cursor);
    } else if (opcode == jui_op_string) {
        value.type = jui_type_string;
        value.text = take_span(cursor, take_word(cursor));
    } else if (opcode == jui_op_path) {
        JuiBytes path = take_span(cursor, take_word(cursor));
        value = node_value(input->data, jui_data_find(input->data, input->context, path));
    } else if (opcode != jui_op_absent) {
        cursor->bad = true;
    }
    return value;
}

static JuiExprStatus step(JuiExpr *expr, Cursor *cursor, const JuiExprInput *input) {
    uint32_t opcode = take_byte(cursor);
    if (opcode == jui_op_call) {
        uint32_t function = take_byte(cursor);
        return open_frame(expr, function, take_byte(cursor));
    }
    if (opcode == jui_op_concat) {
        return open_frame(expr, function_concat, take_byte(cursor));
    }
    JuiValue value = literal(opcode, cursor, input);
    JuiExprStatus status = cursor->bad ? jui_expr_invalid : push(expr, value);
    return status == jui_expr_ok ? settle(expr) : status;
}

JuiExprStatus jui_expr_eval(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    Cursor cursor = {input.code, 0, false};
    JuiExprStatus status = jui_expr_ok;
    expr->stack_used = 0;
    expr->depth = 0;
    expr->scratch_used = 0;
    *result = blank(jui_type_absent);
    while (status == jui_expr_ok && cursor.offset < input.code.length) {
        status = step(expr, &cursor, &input);
    }
    if (status == jui_expr_ok && (cursor.bad || expr->depth != 0 || expr->stack_used != 1)) {
        status = jui_expr_invalid;
    }
    if (status == jui_expr_ok) {
        *result = expr->stack[0];
    }
    return status;
}

static const int32_t bit_values[] = {
    1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536, 131072, 262144, 524288, 1048576, 2097152,
    4194304, 8388608, 16777216, 33554432, 67108864, 134217728, 268435456, 536870912, 1073741824,
};

static int32_t narrowed(int64_t value) {
    if (value >= integer_limit || value <= -integer_limit) {
        return value < 0 ? -integer_limit : integer_limit;
    }
    int64_t magnitude = value < 0 ? -value : value;
    int32_t result = 0;
    for (uint32_t bit = 0; bit < sizeof bit_values / sizeof bit_values[0]; bit++) {
        if ((magnitude >> bit & 1) != 0) {
            result += bit_values[bit];
        }
    }
    return value < 0 ? -result : result;
}

static int64_t rounded_whole(JuiNumber number) {
    while (number.scale > 0) {
        int64_t remainder = number.mantissa % jui_number_base;
        number.mantissa /= jui_number_base;
        number.scale--;
        if (number.scale == 0 && (remainder >= half_base || remainder <= -half_base)) {
            number.mantissa += remainder > 0 ? 1 : -1;
        }
    }
    return number.mantissa;
}

int32_t jui_expr_integer(JuiValue value) {
    if (value.type == jui_type_bool) {
        return value.flag ? 1 : 0;
    }
    if (value.type != jui_type_number || value.number.scale > jui_data_scale_cap) {
        return 0;
    }
    return narrowed(rounded_whole(value.number));
}

static uint32_t operand_bytes(uint32_t opcode, Cursor *cursor) {
    if (opcode == jui_op_number) {
        return mantissa_bytes + 1;
    }
    if (opcode == jui_op_call) {
        return call_operand_bytes;
    }
    if (opcode == jui_op_concat) {
        return 1;
    }
    if (opcode == jui_op_string) {
        return take_word(cursor);
    }
    return 0;
}

bool jui_expr_next_path(JuiBytes code, uint32_t *offset, JuiBytes *path) {
    Cursor cursor = {code, *offset, false};
    while (!cursor.bad && cursor.offset < code.length) {
        uint32_t opcode = take_byte(&cursor);
        if (opcode == jui_op_path) {
            *path = take_span(&cursor, take_word(&cursor));
            *offset = cursor.offset;
            return !cursor.bad;
        }
        take_span(&cursor, operand_bytes(opcode, &cursor));
    }
    *offset = code.length;
    return false;
}
