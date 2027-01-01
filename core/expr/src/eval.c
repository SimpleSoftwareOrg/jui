#include <string.h>

#include "format.h"
#include "rt/conv.h"

typedef struct {
    JuiExpr *expr;
    const JuiExprInput *input;
    RecordsOp instruction;
} Step;

__attribute__((noinline)) void value_blank(JuiType type, JuiValue *value) {
    memset(value, 0, sizeof *value);
    value->type = type;
    value->node = jui_data_none;
}

void value_of_node(const JuiData *data, uint32_t node, JuiValue *value) {
    JuiKind kind = jui_data_kind(data, node);
    value_blank(jui_type_null, value);
    value->node = node;
    if (kind == jui_kind_bool) {
        value->type = jui_type_bool;
        value->flag = jui_data_flag(data, node);
    } else if (kind == jui_kind_number) {
        value->type = jui_type_number;
        value->number = jui_data_number(data, node);
    } else if (kind == jui_kind_string) {
        value->type = jui_type_string;
        value->text = jui_data_text(data, node);
    } else if (kind == jui_kind_object || kind == jui_kind_array) {
        value->type = jui_type_node;
    }
}

uint32_t jui_expr_room(const JuiExpr *expr) {
    return jui_expr_member_cap - expr->member_used - expr->stack_used;
}

static JuiExprStatus push(JuiExpr *expr, const JuiValue *value) {
    if (jui_expr_room(expr) == 0) {
        return jui_expr_full;
    }
    expr->stack_used++;
    expr->members[jui_expr_member_cap - expr->stack_used] = *value;
    return jui_expr_ok;
}

static JuiBytes pool_text(const Step *step) {
    JuiBytes text = {step->input->program.bytes + step->instruction.offset, step->instruction.length};
    return text;
}

static void number_value(const Step *step, JuiValue *value) {
    double number = 0;
    value_blank(jui_type_number, value);
    memcpy(&number, step->input->program.bytes + step->instruction.offset, sizeof number);
    if (!jui_number_from_double(number, &value->number)) {
        value_blank(jui_type_null, value);
    }
}

static void path_value(const Step *step, JuiValue *value) {
    const JuiExprInput *input = step->input;
    uint32_t node = jui_data_find(input->data, input->context, pool_text(step));
    if (node == jui_data_none) {
        value_blank(jui_type_null, value);
    } else {
        value_of_node(input->data, node, value);
    }
}

static void reverse(JuiValue *values, uint32_t count) {
    uint32_t end = count;
    for (uint32_t i = 0; i + 1 < end; i++) {
        end--;
        JuiValue kept = values[i];
        values[i] = values[end];
        values[end] = kept;
    }
}

static JuiExprStatus gather(JuiExpr *expr, JuiType type, uint32_t count) {
    if (count > expr->stack_used) {
        return jui_expr_invalid;
    }
    JuiValue *newest = &expr->members[jui_expr_member_cap - expr->stack_used];
    JuiValue value;
    value_blank(type, &value);
    value.first = conv_low_u16(expr->member_used);
    value.count = conv_low_u16(count);
    expr->stack_used -= count;
    reverse(newest, count);
    memmove(&expr->members[expr->member_used], newest, count * sizeof *newest);
    expr->member_used += count;
    return push(expr, &value);
}

static void scalar_constant(const Step *step, JuiValue *value) {
    if (step->instruction.code == records_op_true || step->instruction.code == records_op_false) {
        value->type = jui_type_bool;
        value->flag = step->instruction.code == records_op_true;
    } else if (step->instruction.code == records_op_number) {
        number_value(step, value);
    } else if (step->instruction.code == records_op_string) {
        value->type = jui_type_string;
        value->text = pool_text(step);
    }
}

static void constant(const Step *step, JuiValue *value) {
    value_blank(jui_type_null, value);
    if (step->instruction.code == records_op_path) {
        path_value(step, value);
    } else if (step->instruction.code == records_op_component) {
        value->type = jui_type_component;
        value->node = step->instruction.index;
    } else {
        scalar_constant(step, value);
    }
}

static void pop(JuiExpr *expr, JuiValue *value) {
    if (expr->stack_used == 0) {
        value_blank(jui_type_absent, value);
        return;
    }
    expr->stack_used--;
    *value = expr->members[jui_expr_member_cap - 1 - expr->stack_used];
}

static JuiExprStatus index_step(const Step *step) {
    if (step->input->index == jui_expr_no_item) {
        return jui_expr_no_template;
    }
    JuiValue offset;
    pop(step->expr, &offset);
    JuiValue value;
    value_blank(jui_type_number, &value);
    int64_t position = step->input->index;
    value.number.mantissa = position + jui_expr_integer_raw(&offset);
    return push(step->expr, &value);
}

static JuiExprStatus call_step(const Step *step) {
    JuiExpr *expr = step->expr;
    expr->called = pool_text(step);
    expr->called_catalog = step->instruction.count;
    expr->called_function = step->instruction.index;
    pop(expr, &expr->arguments);
    return jui_expr_call;
}

static JuiExprStatus concat_step(const Step *step) {
    JuiValue result;
    value_blank(jui_type_null, &result);
    JuiExprStatus status = functions_concat(step->expr, step->input->data, step->instruction.count, &result);
    return status == jui_expr_ok ? push(step->expr, &result) : status;
}

static JuiExprStatus run(const Step *step) {
    switch (step->instruction.code) {
    case records_op_list:
    case records_op_object: {
        bool object = step->instruction.code == records_op_object;
        uint32_t count = step->instruction.count;
        return gather(step->expr, object ? jui_type_object : jui_type_list, object ? count + count : count);
    }
    case records_op_call: return call_step(step);
    case records_op_index: return index_step(step);
    case records_op_concat: return concat_step(step);
    default: {
        JuiValue value;
        constant(step, &value);
        return push(step->expr, &value);
    }
    }
}

uint32_t jui_expr_flat_count_raw(const uint8_t *bytes, uint32_t length) {
    RecordsProgram head = {0, 0};
    RecordsOp last = {0, 0, 0, 0, 0};
    if (length < sizeof head) {
        return 0;
    }
    memcpy(&head, bytes, sizeof head);
    bool read = head.op_count > 1 && records_program_op(bytes, length, head.op_count - 1, &last);
    return read && last.code == records_op_list && last.count == head.op_count - 1 ? last.count : 0;
}

bool jui_expr_flat_item(JuiExpr *expr, const JuiExprInput *input, uint32_t index, JuiValue *item) {
    Step step = {expr, input, {0, 0, 0, 0, 0}};
    if (index >= jui_expr_flat_count(input->program) ||
        !records_program_op(input->program.bytes, input->program.length, index, &step.instruction)) {
        return false;
    }
    expr->scratch_used = 0;
    constant(&step, item);
    return true;
}

JuiExprStatus jui_expr_start_raw(JuiExpr *expr, const JuiExprInput *input) {
    expr->stack_used = 0;
    expr->member_used = expr->kept_members;
    expr->scratch_used = 0;
    expr->called.length = 0;
    expr->position = 0;
    return records_program_check(input->program.bytes, input->program.length, false) ? jui_expr_ok : jui_expr_invalid;
}

static JuiExprStatus steps(JuiExpr *expr, const JuiExprInput *input) {
    Step step = {expr, input, {0, 0, 0, 0, 0}};
    JuiExprStatus status = jui_expr_ok;
    RecordsProgram head;
    memcpy(&head, input->program.bytes, sizeof head);
    while (status == jui_expr_ok && expr->position < head.op_count) {
        records_op_read(input->program.bytes, expr->position, &step.instruction);
        expr->position++;
        status = run(&step);
    }
    return status;
}

JuiExprStatus jui_expr_resume_raw(JuiExpr *expr, const JuiExprInput *input, JuiValue *result) {
    JuiExprStatus status = steps(expr, input);
    value_blank(jui_type_absent, result);
    if (status == jui_expr_ok && expr->stack_used == 1) {
        pop(expr, result);
        return jui_expr_ok;
    }
    return status == jui_expr_ok ? jui_expr_invalid : status;
}

static void arguments_release(JuiExpr *expr) {
    uint32_t lowest = expr->arguments.first;
    for (uint32_t i = expr->member_used; i > lowest; i--) {
        const JuiValue *member = &expr->members[i - 1];
        bool gathered = member->type == jui_type_list || member->type == jui_type_object;
        lowest = gathered && member->first < lowest ? member->first : lowest;
    }
    expr->member_used = lowest;
}

JuiExprStatus jui_expr_answer_raw(JuiExpr *expr, const JuiValue *value) {
    bool newest = expr->arguments.type == jui_type_object && expr->arguments.first + expr->arguments.count == expr->member_used;
    if (newest && value->type <= jui_type_node) {
        arguments_release(expr);
    }
    return push(expr, value);
}

bool jui_expr_next_path_raw(const uint8_t *bytes, uint32_t length, uint32_t *position, JuiBytes *path) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    while (records_program_op(bytes, length, *position, &instruction)) {
        *position += 1;
        if (instruction.code == records_op_path) {
            path->bytes = bytes + instruction.offset;
            path->length = instruction.length;
            return true;
        }
    }
    return false;
}
