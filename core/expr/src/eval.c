#include <string.h>

#include "format.h"

typedef struct {
    JuiExpr *expr;
    const JuiExprInput *input;
    RecordsOp instruction;
} Step;

JuiValue value_blank(JuiType type) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = type;
    value.node = jui_data_none;
    return value;
}

JuiValue value_of_node(const JuiData *data, uint32_t node) {
    JuiKind kind = jui_data_kind(data, node);
    JuiValue value = value_blank(jui_type_null);
    value.node = node;
    if (kind == jui_kind_bool) {
        value.type = jui_type_bool;
        value.flag = jui_data_flag(data, node);
    } else if (kind == jui_kind_number) {
        value.type = jui_type_number;
        value.number = jui_data_number(data, node);
    } else if (kind == jui_kind_string) {
        value.type = jui_type_string;
        value.text = jui_data_text(data, node);
    } else if (kind == jui_kind_object || kind == jui_kind_array) {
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

static JuiBytes pool_text(const Step *step) {
    JuiBytes text = {step->input->program.bytes + step->instruction.offset, step->instruction.length};
    return text;
}

static JuiValue number_value(const Step *step) {
    double number = 0;
    JuiValue value = value_blank(jui_type_number);
    memcpy(&number, step->input->program.bytes + step->instruction.offset, sizeof number);
    if (!jui_number_from_double(number, &value.number)) {
        value = value_blank(jui_type_null);
    }
    return value;
}

static JuiValue path_value(const Step *step) {
    const JuiExprInput *input = step->input;
    uint32_t node = jui_data_find(input->data, input->context, pool_text(step));
    return node == jui_data_none ? value_blank(jui_type_null) : value_of_node(input->data, node);
}

static JuiExprStatus gather(JuiExpr *expr, JuiType type, uint32_t count) {
    if (count > expr->stack_used || count > jui_expr_member_cap - expr->member_used) {
        return count > expr->stack_used ? jui_expr_invalid : jui_expr_full;
    }
    JuiValue value = value_blank(type);
    value.first = expr->member_used;
    value.count = count;
    expr->stack_used -= count;
    memcpy(&expr->members[expr->member_used], &expr->stack[expr->stack_used], count * sizeof expr->stack[0]);
    expr->member_used += count;
    return push(expr, value);
}

static JuiValue flag_value(bool flag) {
    JuiValue value = value_blank(jui_type_bool);
    value.flag = flag;
    return value;
}

static JuiValue constant(const Step *step) {
    JuiValue value = value_blank(jui_type_null);
    switch (step->instruction.code) {
    case records_op_true:
    case records_op_false: return flag_value(step->instruction.code == records_op_true);
    case records_op_number: return number_value(step);
    case records_op_string:
        value.type = jui_type_string;
        value.text = pool_text(step);
        return value;
    case records_op_path: return path_value(step);
    case records_op_component:
        value.type = jui_type_component;
        value.node = step->instruction.index;
        return value;
    default: return value;
    }
}

static JuiValue pop(JuiExpr *expr) {
    if (expr->stack_used == 0) {
        return value_blank(jui_type_absent);
    }
    expr->stack_used--;
    return expr->stack[expr->stack_used];
}

static JuiExprStatus index_step(const Step *step) {
    if (step->input->index == jui_expr_no_item) {
        return jui_expr_no_template;
    }
    JuiValue offset = pop(step->expr);
    JuiValue value = value_blank(jui_type_number);
    int64_t position = step->input->index;
    value.number.mantissa = position + jui_expr_integer(offset);
    return push(step->expr, value);
}

static JuiExprStatus pend(const Step *step, JuiValue arguments) {
    JuiExpr *expr = step->expr;
    expr->called = pool_text(step);
    expr->called_catalog = step->instruction.count;
    expr->called_function = step->instruction.index;
    expr->arguments = arguments;
    return jui_expr_call;
}

static JuiExprStatus call_step(const Step *step) {
    JuiValue arguments = pop(step->expr);
    if (step->expr->delegate) {
        return pend(step, arguments);
    }
    JuiValue result = value_blank(jui_type_null);
    JuiExprStatus status = functions_call(step->expr, pool_text(step), arguments, &result);
    if (status == jui_expr_unknown_function && step->expr->capture && step->instruction.count < records_cap_catalog) {
        step->expr->called = pool_text(step);
        step->expr->called_catalog = step->instruction.count;
        return push(step->expr, arguments);
    }
    return status == jui_expr_ok ? push(step->expr, result) : status;
}

static JuiExprStatus concat_step(const Step *step) {
    JuiValue result = value_blank(jui_type_null);
    JuiExprStatus status = functions_concat(step->expr, step->input->data, step->instruction.count, &result);
    return status == jui_expr_ok ? push(step->expr, result) : status;
}

static JuiExprStatus run(const Step *step) {
    switch (step->instruction.code) {
    case records_op_list: return gather(step->expr, jui_type_list, step->instruction.count);
    case records_op_object: return gather(step->expr, jui_type_object, step->instruction.count + step->instruction.count);
    case records_op_call: return call_step(step);
    case records_op_index: return index_step(step);
    case records_op_concat: return concat_step(step);
    default: return push(step->expr, constant(step));
    }
}

JuiExprStatus jui_expr_start(JuiExpr *expr, JuiExprInput input) {
    expr->stack_used = 0;
    expr->member_used = 0;
    expr->scratch_used = 0;
    expr->called.length = 0;
    expr->position = 0;
    expr->delegate = true;
    return records_program_check(input.program.bytes, input.program.length, false) ? jui_expr_ok : jui_expr_invalid;
}

static JuiExprStatus steps(JuiExpr *expr, const JuiExprInput *input) {
    Step step = {expr, input, {0, 0, 0, 0, 0}};
    JuiExprStatus status = jui_expr_ok;
    while (status == jui_expr_ok && records_program_op(input->program.bytes, input->program.length, expr->position, &step.instruction)) {
        expr->position++;
        status = run(&step);
    }
    return status;
}

JuiExprStatus jui_expr_resume(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    JuiExprStatus status = steps(expr, &input);
    *result = value_blank(jui_type_absent);
    if (status == jui_expr_ok && expr->stack_used == 1) {
        *result = expr->stack[0];
    }
    return status == jui_expr_ok && expr->stack_used != 1 ? jui_expr_invalid : status;
}

JuiExprStatus jui_expr_answer(JuiExpr *expr, JuiValue value) {
    return push(expr, value);
}

JuiExprStatus jui_expr_eval(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    JuiExprStatus status = jui_expr_start(expr, input);
    expr->delegate = false;
    *result = value_blank(jui_type_absent);
    return status == jui_expr_ok ? jui_expr_resume(expr, input, result) : status;
}

bool jui_expr_next_path(JuiBytes program, uint32_t *position, JuiBytes *path) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    while (records_program_op(program.bytes, program.length, *position, &instruction)) {
        *position += 1;
        if (instruction.code == records_op_path) {
            path->bytes = program.bytes + instruction.offset;
            path->length = instruction.length;
            return true;
        }
    }
    return false;
}
