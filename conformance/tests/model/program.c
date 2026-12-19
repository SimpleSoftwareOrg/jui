#include <stddef.h>
#include <string.h>

#include "conformance/tests/model/internal.h"

static void push(Model *model, uint32_t node) {
    if (model->depth < records_cap_program_stack) {
        model->stack[model->depth] = node;
        model->depth++;
    }
}

static uint32_t pop(Model *model) {
    if (model->depth == 0) {
        return 0;
    }
    model->depth--;
    return model->stack[model->depth];
}

static VText operand(const uint8_t *program, const RecordsOp *instruction) {
    VText text = {program + instruction->offset, instruction->length};
    return text;
}

static uint32_t gather(Model *model, uint32_t kind, uint32_t count) {
    uint32_t container = vtree_add(&model->tree, kind);
    uint32_t base = model->depth >= count ? model->depth - count : 0;
    for (uint32_t i = base; i < model->depth; i++) {
        vtree_append(&model->tree, container, model->stack[i]);
    }
    model->depth = base;
    return container;
}

static uint32_t gather_pairs(Model *model, uint32_t count) {
    VTree *tree = &model->tree;
    uint32_t object = vtree_add(tree, vtree_object);
    uint32_t base = model->depth >= count * 2 ? model->depth - count * 2 : 0;
    for (uint32_t i = base; i + 1 < model->depth; i += 2) {
        uint32_t key = model->stack[i];
        uint32_t value = model->stack[i + 1];
        vtree_set_key(tree, value, vtree_text(tree, key));
        vtree_release(tree, key);
        vtree_put(tree, object, value);
    }
    model->depth = base;
    return object;
}

static uint32_t binding(Model *model, VText path) {
    uint32_t object = vtree_add(&model->tree, vtree_object);
    model_member(model, object, "@path", vtree_add_text(&model->tree, vtree_string, path));
    return object;
}

static uint32_t call(Model *model, VText name, uint32_t catalog) {
    VTree *tree = &model->tree;
    uint32_t args = pop(model);
    uint32_t object = vtree_add(tree, vtree_object);
    model_member(model, object, "@call", vtree_add_text(tree, vtree_string, name));
    model_member(model, object, "args", args);
    if (catalog < records_cap_catalog && model->catalog_name[catalog] != 0) {
        model_member(model, object, "catalogId", vtree_add_text(tree, vtree_string, vtree_text(tree, model->catalog_name[catalog])));
    }
    return object;
}

static uint32_t index_call(Model *model) {
    VTree *tree = &model->tree;
    uint32_t args = vtree_add(tree, vtree_object);
    model_member(model, args, "offset", pop(model));
    uint32_t object = vtree_add(tree, vtree_object);
    model_member(model, object, "@call", vtree_add_text(tree, vtree_string, vtree_cstring("@index")));
    model_member(model, object, "args", args);
    return object;
}

static uint32_t concat(Model *model, uint32_t count) {
    uint32_t parts = gather(model, vtree_array, count);
    uint32_t object = vtree_add(&model->tree, vtree_object);
    model_member(model, object, "@concat", parts);
    return object;
}

static uint32_t constant(Model *model, const uint8_t *program, const RecordsOp *instruction) {
    double number = 0.0;
    switch (instruction->code) {
    case records_op_true:
        return vtree_add(&model->tree, vtree_true);
    case records_op_false:
        return vtree_add(&model->tree, vtree_false);
    case records_op_number:
        memcpy(&number, program + instruction->offset, sizeof number);
        return vtree_add_number(&model->tree, number);
    case records_op_string:
        return vtree_add_text(&model->tree, vtree_string, operand(program, instruction));
    default:
        return vtree_add(&model->tree, vtree_null);
    }
}

static uint32_t compound(Model *model, const uint8_t *program, const RecordsOp *instruction) {
    switch (instruction->code) {
    case records_op_list:
        return gather(model, vtree_array, instruction->count);
    case records_op_object:
        return gather_pairs(model, instruction->count);
    case records_op_path:
        return binding(model, operand(program, instruction));
    case records_op_call:
        return call(model, operand(program, instruction), instruction->count);
    case records_op_index:
        return index_call(model);
    case records_op_component:
        return model_slot(model, instruction->index);
    case records_op_concat:
        return concat(model, instruction->count);
    default:
        return constant(model, program, instruction);
    }
}

static void unwind(Model *model) {
    while (model->depth > 0) {
        vtree_release(&model->tree, pop(model));
    }
}

uint32_t model_program_bytes(Model *model, const uint8_t *program, uint32_t length) {
    RecordsOp instruction;
    model->depth = 0;
    if (!records_program_check(program, length, false)) {
        return 0;
    }
    for (uint32_t position = 0; records_program_op(program, length, position, &instruction); position++) {
        push(model, compound(model, program, &instruction));
    }
    uint32_t result = model->depth == 1 ? pop(model) : 0;
    unwind(model);
    return result;
}

uint32_t model_program(Model *model, const RecordsHeader *header, RecordsSpan span) {
    return model_program_bytes(model, records_span_bytes(header, span), span.length);
}
